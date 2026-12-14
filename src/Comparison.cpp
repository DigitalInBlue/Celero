///
/// \author	John Farrier
///
/// \copyright Copyright 2026 John Farrier
///
/// Licensed under the Apache License, Version 2.0 (the "License");
/// you may not use this file except in compliance with the License.
/// You may obtain a copy of the License at
///
/// http://www.apache.org/licenses/LICENSE-2.0
///
/// Unless required by applicable law or agreed to in writing, software
/// distributed under the License is distributed on an "AS IS" BASIS,
/// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
/// See the License for the specific language governing permissions and
/// limitations under the License.
///

#include <celero/Benchmark.h>
#include <celero/Comparison.h>
#include <celero/Experiment.h>
#include <celero/ExperimentResult.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <random>
#include <stdexcept>

using namespace celero;

namespace
{
	///
	/// Computes the same median as Quantile(values, 0.5) in linear time, reordering values.
	///
	double MedianInPlace(std::vector<double>& values)
	{
		const auto middle = values.size() / 2;
		std::nth_element(std::begin(values), std::begin(values) + static_cast<std::ptrdiff_t>(middle), std::end(values));
		const auto upper = values[middle];

		if(values.size() % 2 == 1)
		{
			return upper;
		}

		const auto lower = *std::max_element(std::begin(values), std::begin(values) + static_cast<std::ptrdiff_t>(middle));

		if(lower == upper)
		{
			return upper;
		}

		return lower + 0.5 * (upper - lower);
	}
} // namespace

double comparison::Quantile(std::vector<double> values, double q)
{
	if(values.empty() == true)
	{
		throw std::invalid_argument("Quantile requires at least one value.");
	}

	if((q < 0.0) || (q > 1.0) || (std::isnan(q) == true))
	{
		throw std::invalid_argument("Quantile probability must be in [0, 1].");
	}

	std::sort(std::begin(values), std::end(values));

	const auto position = q * static_cast<double>(values.size() - 1);
	const auto lower = static_cast<size_t>(std::floor(position));
	const auto upper = std::min(lower + 1, values.size() - 1);
	const auto fraction = position - static_cast<double>(lower);

	if((fraction == 0.0) || (values[upper] == values[lower]))
	{
		return values[lower];
	}

	return values[lower] + fraction * (values[upper] - values[lower]);
}

std::vector<double> comparison::PerIterationSamples(const ExperimentResult& x)
{
	std::vector<double> perIteration;
	const auto iterations = x.getProblemSpaceIterations();

	if(iterations == 0)
	{
		return perIteration;
	}

	const auto& samples = x.getRunTimeSamples();
	perIteration.reserve(samples.size());

	for(const auto sample : samples)
	{
		perIteration.push_back(static_cast<double>(sample) / static_cast<double>(iterations));
	}

	return perIteration;
}

bool comparison::IsTargetMissed(const ExperimentResult& x)
{
	const auto parent = x.getExperiment();

	if(x.getFailure() == true || parent == nullptr)
	{
		return false;
	}

	return (parent->getBaselineTarget() > 0.0) && (x.getBaselineMeasurement() > parent->getBaselineTarget());
}

double comparison::MannWhitneyPValue(const std::vector<double>& a, const std::vector<double>& b)
{
	if(a.empty() == true || b.empty() == true)
	{
		throw std::invalid_argument("MannWhitneyPValue requires two non-empty samples.");
	}

	std::vector<std::pair<double, bool>> combined;
	combined.reserve(a.size() + b.size());

	for(const auto value : a)
	{
		combined.emplace_back(value, true);
	}

	for(const auto value : b)
	{
		combined.emplace_back(value, false);
	}

	std::sort(std::begin(combined), std::end(combined),
			  [](const std::pair<double, bool>& lhs, const std::pair<double, bool>& rhs) { return lhs.first < rhs.first; });

	auto rankSumA = 0.0;
	auto tieTerm = 0.0;
	size_t i = 0;

	while(i < combined.size())
	{
		size_t j = i + 1;

		while(j < combined.size() && combined[j].first == combined[i].first)
		{
			++j;
		}

		const auto tieCount = static_cast<double>(j - i);
		const auto averageRank = (static_cast<double>(i + 1) + static_cast<double>(j)) / 2.0;

		for(size_t k = i; k < j; ++k)
		{
			if(combined[k].second == true)
			{
				rankSumA += averageRank;
			}
		}

		tieTerm += tieCount * tieCount * tieCount - tieCount;
		i = j;
	}

	const auto n1 = static_cast<double>(a.size());
	const auto n2 = static_cast<double>(b.size());
	const auto n = n1 + n2;

	const auto u = rankSumA - n1 * (n1 + 1.0) / 2.0;
	const auto mean = n1 * n2 / 2.0;
	const auto variance = n1 * n2 / 12.0 * ((n + 1.0) - tieTerm / (n * (n - 1.0)));

	if(variance <= 0.0)
	{
		return 1.0;
	}

	const auto z = std::max(0.0, std::fabs(u - mean) - 0.5) / std::sqrt(variance);
	return std::min(1.0, std::erfc(z / std::sqrt(2.0)));
}

comparison::ConfidenceInterval comparison::BootstrapRatioOfMedians(const std::vector<double>& experiment, const std::vector<double>& baseline,
																   uint64_t resamples, double confidence, uint64_t seed)
{
	if(experiment.empty() == true || baseline.empty() == true)
	{
		throw std::invalid_argument("BootstrapRatioOfMedians requires two non-empty samples.");
	}

	if(resamples == 0)
	{
		throw std::invalid_argument("BootstrapRatioOfMedians requires at least one resample.");
	}

	if(!(confidence > 0.0 && confidence < 1.0))
	{
		throw std::invalid_argument("BootstrapRatioOfMedians confidence must be in (0, 1).");
	}

	std::mt19937_64 engine(seed); // NOSONAR

	auto resample = [&engine](const std::vector<double>& source, std::vector<double>& destination)
	{
		const auto size = static_cast<uint64_t>(source.size());

		for(auto& value : destination)
		{
			value = source[static_cast<size_t>(engine() % size)];
		}
	};

	std::vector<double> experimentResample(experiment.size());
	std::vector<double> baselineResample(baseline.size());
	std::vector<double> ratios;
	ratios.reserve(static_cast<size_t>(resamples));

	for(uint64_t r = 0; r < resamples; ++r)
	{
		resample(experiment, experimentResample);
		resample(baseline, baselineResample);

		const auto experimentMedian = MedianInPlace(experimentResample);
		const auto baselineMedian = MedianInPlace(baselineResample);

		ratios.push_back(baselineMedian > 0.0 ? experimentMedian / baselineMedian : std::numeric_limits<double>::infinity());
	}

	const auto tail = (1.0 - confidence) / 2.0;

	ConfidenceInterval interval;
	interval.low = Quantile(ratios, tail);
	interval.high = Quantile(ratios, 1.0 - tail);
	return interval;
}

const char* comparison::ToString(Verdict x)
{
	switch(x)
	{
		case Verdict::Baseline:
			return "baseline";
		case Verdict::Failed:
			return "failed";
		case Verdict::NoBaseline:
			return "no-baseline";
		case Verdict::InsufficientSamples:
			return "insufficient-samples";
		case Verdict::Unmeasurable:
			return "unmeasurable";
		case Verdict::Faster:
			return "faster";
		case Verdict::Slower:
			return "slower";
		case Verdict::Indistinguishable:
			return "indistinguishable";
	}

	return "unknown";
}

comparison::ComparisonResult comparison::Compare(const ExperimentResult& experiment, const ExperimentResult* baseline,
												 const ComparisonOptions& options)
{
	ComparisonResult result;

	if(experiment.getExperiment() != nullptr && experiment.getExperiment()->getIsBaselineCase() == true)
	{
		result.verdict = Verdict::Baseline;
		return result;
	}

	if(experiment.getFailure() == true || (baseline != nullptr && baseline->getFailure() == true))
	{
		result.verdict = Verdict::Failed;
		return result;
	}

	if(baseline == nullptr)
	{
		result.verdict = Verdict::NoBaseline;
		return result;
	}

	const auto experimentSamples = PerIterationSamples(experiment);
	const auto baselineSamples = PerIterationSamples(*baseline);

	if(experimentSamples.size() < MinimumSamples || baselineSamples.size() < MinimumSamples)
	{
		result.verdict = Verdict::InsufficientSamples;
		return result;
	}

	const auto experimentMedian = Quantile(experimentSamples, 0.5);
	const auto baselineMedian = Quantile(baselineSamples, 0.5);

	if(experimentMedian <= 0.0 || baselineMedian <= 0.0)
	{
		result.verdict = Verdict::Unmeasurable;
		return result;
	}

	const auto interval = BootstrapRatioOfMedians(experimentSamples, baselineSamples, options.resamples, options.confidence, options.seed);

	result.ratioOfMedians = experimentMedian / baselineMedian;
	result.ciLow = interval.low;
	result.ciHigh = interval.high;
	result.pValue = MannWhitneyPValue(experimentSamples, baselineSamples);

	if(result.pValue < options.alpha && result.ciHigh < 1.0)
	{
		result.verdict = Verdict::Faster;
	}
	else if(result.pValue < options.alpha && result.ciLow > 1.0)
	{
		result.verdict = Verdict::Slower;
	}
	else
	{
		result.verdict = Verdict::Indistinguishable;
	}

	return result;
}

comparison::ComparisonResult comparison::Compare(const ExperimentResult& experiment, const ComparisonOptions& options)
{
	std::shared_ptr<ExperimentResult> baseline;
	const auto parent = experiment.getExperiment();

	if(parent != nullptr)
	{
		const auto benchmark = parent->getBenchmark();

		if(benchmark != nullptr && benchmark->getBaseline() != nullptr)
		{
			baseline = benchmark->getBaseline()->getResultByValue(experiment.getProblemSpaceValue());
		}
	}

	return Compare(experiment, baseline.get(), options);
}
