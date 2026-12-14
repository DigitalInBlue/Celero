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
#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <vector>

namespace
{
	constexpr uint64_t ComparisonSampleCount{30};

	void AddSyntheticSamples(celero::ExperimentResult& result, uint64_t iterations, uint64_t perIterationBase, uint64_t sampleCount)
	{
		result.setProblemSpaceValue(std::make_shared<celero::TestFixture::ExperimentValue>(0, static_cast<int64_t>(iterations)));

		for(uint64_t i = 0; i < sampleCount; ++i)
		{
			result.addRunTimeSample(iterations * (perIterationBase + i % 5));
		}
	}

	std::vector<double> Sequence(double first, double last)
	{
		std::vector<double> values;

		for(int64_t step = 0; first + static_cast<double>(step) <= last; ++step)
		{
			values.push_back(first + static_cast<double>(step));
		}

		return values;
	}
} // namespace

TEST(Comparison, QuantileInterpolatesBetweenOrderStatistics)
{
	const std::vector<double> values{4.0, 1.0, 3.0, 2.0};

	EXPECT_DOUBLE_EQ(2.5, celero::comparison::Quantile(values, 0.5));
	EXPECT_DOUBLE_EQ(1.75, celero::comparison::Quantile(values, 0.25));
	EXPECT_DOUBLE_EQ(1.0, celero::comparison::Quantile(values, 0.0));
	EXPECT_DOUBLE_EQ(4.0, celero::comparison::Quantile(values, 1.0));
}

TEST(Comparison, QuantileOfSingleValueIsThatValue)
{
	const std::vector<double> values{7.0};

	EXPECT_DOUBLE_EQ(7.0, celero::comparison::Quantile(values, 0.0));
	EXPECT_DOUBLE_EQ(7.0, celero::comparison::Quantile(values, 0.95));
	EXPECT_DOUBLE_EQ(7.0, celero::comparison::Quantile(values, 1.0));
}

TEST(Comparison, QuantileRejectsEmptyInputAndInvalidProbability)
{
	EXPECT_THROW(celero::comparison::Quantile({}, 0.5), std::invalid_argument);
	EXPECT_THROW(celero::comparison::Quantile({1.0}, -0.1), std::invalid_argument);
	EXPECT_THROW(celero::comparison::Quantile({1.0}, 1.1), std::invalid_argument);
}

TEST(Comparison, PerIterationSamplesDividesEachSampleByIterations)
{
	celero::ExperimentResult result(nullptr);
	result.setProblemSpaceValue(std::make_shared<celero::TestFixture::ExperimentValue>(0, 4));
	result.addRunTimeSample(40);
	result.addRunTimeSample(10);
	result.addRunTimeSample(20);

	const std::vector<double> expected{10.0, 2.5, 5.0};
	EXPECT_EQ(expected, celero::comparison::PerIterationSamples(result));
}

TEST(Comparison, PerIterationSamplesIsEmptyWithoutIterations)
{
	celero::ExperimentResult result(nullptr);
	result.addRunTimeSample(40);

	EXPECT_TRUE(celero::comparison::PerIterationSamples(result).empty());
}

TEST(Comparison, MannWhitneyPValueForSeparatedSamples)
{
	const auto low = Sequence(1.0, 5.0);
	const auto high = Sequence(6.0, 10.0);

	EXPECT_NEAR(0.0122, celero::comparison::MannWhitneyPValue(low, high), 1e-3);
	EXPECT_DOUBLE_EQ(celero::comparison::MannWhitneyPValue(low, high), celero::comparison::MannWhitneyPValue(high, low));
}

TEST(Comparison, MannWhitneyPValueIsOneForIdenticalConstantSamples)
{
	const std::vector<double> constant(10, 3.0);

	EXPECT_DOUBLE_EQ(1.0, celero::comparison::MannWhitneyPValue(constant, constant));
}

TEST(Comparison, MannWhitneyPValueRejectsEmptySample)
{
	EXPECT_THROW(celero::comparison::MannWhitneyPValue({}, {1.0}), std::invalid_argument);
	EXPECT_THROW(celero::comparison::MannWhitneyPValue({1.0}, {}), std::invalid_argument);
}

TEST(Comparison, BootstrapRatioOfMediansOfConstantSamplesIsExact)
{
	const std::vector<double> experiment(10, 200.0);
	const std::vector<double> baseline(10, 100.0);

	const auto interval = celero::comparison::BootstrapRatioOfMedians(experiment, baseline, 2000, 0.95, 0);
	EXPECT_DOUBLE_EQ(2.0, interval.low);
	EXPECT_DOUBLE_EQ(2.0, interval.high);
}

TEST(Comparison, BootstrapRatioOfMediansIsDeterministicForSeedAndContainsPointEstimate)
{
	const auto experiment = Sequence(50.0, 79.0);
	const auto baseline = Sequence(100.0, 129.0);
	const auto ratio = celero::comparison::Quantile(experiment, 0.5) / celero::comparison::Quantile(baseline, 0.5);

	const auto first = celero::comparison::BootstrapRatioOfMedians(experiment, baseline, 2000, 0.95, 42);
	const auto second = celero::comparison::BootstrapRatioOfMedians(experiment, baseline, 2000, 0.95, 42);

	EXPECT_EQ(first.low, second.low);
	EXPECT_EQ(first.high, second.high);
	EXPECT_LE(first.low, ratio);
	EXPECT_GE(first.high, ratio);
	EXPECT_LT(first.low, first.high);
}

TEST(Comparison, BootstrapRatioOfMediansRejectsInvalidArguments)
{
	const std::vector<double> sample{1.0, 2.0};

	EXPECT_THROW(celero::comparison::BootstrapRatioOfMedians({}, sample, 10, 0.95, 0), std::invalid_argument);
	EXPECT_THROW(celero::comparison::BootstrapRatioOfMedians(sample, {}, 10, 0.95, 0), std::invalid_argument);
	EXPECT_THROW(celero::comparison::BootstrapRatioOfMedians(sample, sample, 0, 0.95, 0), std::invalid_argument);
	EXPECT_THROW(celero::comparison::BootstrapRatioOfMedians(sample, sample, 10, 0.0, 0), std::invalid_argument);
	EXPECT_THROW(celero::comparison::BootstrapRatioOfMedians(sample, sample, 10, 1.0, 0), std::invalid_argument);
}

TEST(Comparison, CompareReportsFasterForLowerPerIterationTime)
{
	celero::ExperimentResult experiment(nullptr);
	celero::ExperimentResult baseline(nullptr);
	AddSyntheticSamples(experiment, 10, 50, ComparisonSampleCount);
	AddSyntheticSamples(baseline, 10, 100, ComparisonSampleCount);

	const auto result = celero::comparison::Compare(experiment, &baseline, celero::comparison::ComparisonOptions{});

	EXPECT_EQ(celero::comparison::Verdict::Faster, result.verdict);
	EXPECT_LT(result.ciHigh, 1.0);
	EXPECT_LT(result.pValue, 0.05);
	EXPECT_DOUBLE_EQ(52.0 / 102.0, result.ratioOfMedians);
}

TEST(Comparison, CompareReportsSlowerForHigherPerIterationTime)
{
	celero::ExperimentResult experiment(nullptr);
	celero::ExperimentResult baseline(nullptr);
	AddSyntheticSamples(experiment, 10, 100, ComparisonSampleCount);
	AddSyntheticSamples(baseline, 10, 50, ComparisonSampleCount);

	const auto result = celero::comparison::Compare(experiment, &baseline, celero::comparison::ComparisonOptions{});

	EXPECT_EQ(celero::comparison::Verdict::Slower, result.verdict);
	EXPECT_GT(result.ciLow, 1.0);
}

TEST(Comparison, CompareReportsIndistinguishableForEqualDistributions)
{
	celero::ExperimentResult experiment(nullptr);
	celero::ExperimentResult baseline(nullptr);
	AddSyntheticSamples(experiment, 10, 100, ComparisonSampleCount);
	AddSyntheticSamples(baseline, 10, 100, ComparisonSampleCount);

	const auto result = celero::comparison::Compare(experiment, &baseline, celero::comparison::ComparisonOptions{});

	EXPECT_EQ(celero::comparison::Verdict::Indistinguishable, result.verdict);
	EXPECT_DOUBLE_EQ(1.0, result.ratioOfMedians);
}

TEST(Comparison, CompareNormalizesByIterationsBeforeComparing)
{
	celero::ExperimentResult experiment(nullptr);
	celero::ExperimentResult baseline(nullptr);
	AddSyntheticSamples(experiment, 40, 100, ComparisonSampleCount);
	AddSyntheticSamples(baseline, 10, 100, ComparisonSampleCount);

	const auto result = celero::comparison::Compare(experiment, &baseline, celero::comparison::ComparisonOptions{});

	EXPECT_EQ(celero::comparison::Verdict::Indistinguishable, result.verdict);
	EXPECT_DOUBLE_EQ(1.0, result.ratioOfMedians);
}

TEST(Comparison, CompareReportsIndistinguishableWhenAlphaIsZero)
{
	celero::ExperimentResult experiment(nullptr);
	celero::ExperimentResult baseline(nullptr);
	AddSyntheticSamples(experiment, 10, 50, ComparisonSampleCount);
	AddSyntheticSamples(baseline, 10, 100, ComparisonSampleCount);

	celero::comparison::ComparisonOptions options;
	options.alpha = 0.0;

	EXPECT_EQ(celero::comparison::Verdict::Indistinguishable, celero::comparison::Compare(experiment, &baseline, options).verdict);
}

TEST(Comparison, CompareReportsInsufficientSamples)
{
	celero::ExperimentResult experiment(nullptr);
	celero::ExperimentResult baseline(nullptr);
	AddSyntheticSamples(experiment, 10, 50, celero::comparison::MinimumSamples - 1);
	AddSyntheticSamples(baseline, 10, 100, ComparisonSampleCount);

	const auto result = celero::comparison::Compare(experiment, &baseline, celero::comparison::ComparisonOptions{});

	EXPECT_EQ(celero::comparison::Verdict::InsufficientSamples, result.verdict);
	EXPECT_TRUE(std::isnan(result.pValue));
}

TEST(Comparison, CompareReportsUnmeasurableForZeroMedian)
{
	celero::ExperimentResult experiment(nullptr);
	celero::ExperimentResult baseline(nullptr);
	experiment.setProblemSpaceValue(std::make_shared<celero::TestFixture::ExperimentValue>(0, 10));

	for(uint64_t i = 0; i < ComparisonSampleCount; ++i)
	{
		experiment.addRunTimeSample(0);
	}

	AddSyntheticSamples(baseline, 10, 100, ComparisonSampleCount);

	EXPECT_EQ(celero::comparison::Verdict::Unmeasurable,
			  celero::comparison::Compare(experiment, &baseline, celero::comparison::ComparisonOptions{}).verdict);
}

TEST(Comparison, CompareReportsFailedWhenEitherResultFailed)
{
	celero::ExperimentResult experiment(nullptr);
	celero::ExperimentResult baseline(nullptr);
	AddSyntheticSamples(experiment, 10, 50, ComparisonSampleCount);
	AddSyntheticSamples(baseline, 10, 100, ComparisonSampleCount);

	baseline.setFailure(true);
	EXPECT_EQ(celero::comparison::Verdict::Failed,
			  celero::comparison::Compare(experiment, &baseline, celero::comparison::ComparisonOptions{}).verdict);

	baseline.setFailure(false);
	experiment.setFailure(true);
	EXPECT_EQ(celero::comparison::Verdict::Failed, celero::comparison::Compare(experiment, nullptr, celero::comparison::ComparisonOptions{}).verdict);
}

TEST(Comparison, CompareReportsNoBaselineWithoutBaselineResult)
{
	celero::ExperimentResult experiment(nullptr);
	AddSyntheticSamples(experiment, 10, 50, ComparisonSampleCount);

	EXPECT_EQ(celero::comparison::Verdict::NoBaseline,
			  celero::comparison::Compare(experiment, nullptr, celero::comparison::ComparisonOptions{}).verdict);
}

TEST(Comparison, CompareReportsBaselineForBaselineExperimentResult)
{
	celero::Experiment baselineExperiment{std::weak_ptr<celero::Benchmark>{}};
	baselineExperiment.setIsBaselineCase(true);

	celero::ExperimentResult result(&baselineExperiment);
	AddSyntheticSamples(result, 10, 100, ComparisonSampleCount);

	EXPECT_EQ(celero::comparison::Verdict::Baseline, celero::comparison::Compare(result, &result, celero::comparison::ComparisonOptions{}).verdict);
}

TEST(Comparison, CompareFindsBaselineResultByProblemSpaceValue)
{
	auto benchmark = std::make_shared<celero::Benchmark>("ComparisonLookupGroup");

	auto baselineExperiment = std::make_shared<celero::Experiment>(benchmark);
	baselineExperiment->setIsBaselineCase(true);
	baselineExperiment->addProblemSpace(std::make_shared<celero::TestFixture::ExperimentValue>(7, 10));
	benchmark->setBaseline(baselineExperiment);

	auto experiment = std::make_shared<celero::Experiment>(benchmark);
	experiment->addProblemSpace(std::make_shared<celero::TestFixture::ExperimentValue>(7, 10));
	experiment->addProblemSpace(std::make_shared<celero::TestFixture::ExperimentValue>(8, 10));
	benchmark->addExperiment(experiment);

	for(uint64_t i = 0; i < ComparisonSampleCount; ++i)
	{
		baselineExperiment->getResult(0)->addRunTimeSample(10 * (100 + i % 5));
		experiment->getResult(0)->addRunTimeSample(10 * (50 + i % 5));
		experiment->getResult(1)->addRunTimeSample(10 * (50 + i % 5));
	}

	const celero::comparison::ComparisonOptions options;
	EXPECT_EQ(celero::comparison::Verdict::Faster, celero::comparison::Compare(*experiment->getResult(0), options).verdict);
	EXPECT_EQ(celero::comparison::Verdict::NoBaseline, celero::comparison::Compare(*experiment->getResult(1), options).verdict);
	EXPECT_EQ(celero::comparison::Verdict::Baseline, celero::comparison::Compare(*baselineExperiment->getResult(0), options).verdict);
}

TEST(Comparison, VerdictNames)
{
	EXPECT_STREQ("baseline", celero::comparison::ToString(celero::comparison::Verdict::Baseline));
	EXPECT_STREQ("failed", celero::comparison::ToString(celero::comparison::Verdict::Failed));
	EXPECT_STREQ("no-baseline", celero::comparison::ToString(celero::comparison::Verdict::NoBaseline));
	EXPECT_STREQ("insufficient-samples", celero::comparison::ToString(celero::comparison::Verdict::InsufficientSamples));
	EXPECT_STREQ("unmeasurable", celero::comparison::ToString(celero::comparison::Verdict::Unmeasurable));
	EXPECT_STREQ("faster", celero::comparison::ToString(celero::comparison::Verdict::Faster));
	EXPECT_STREQ("slower", celero::comparison::ToString(celero::comparison::Verdict::Slower));
	EXPECT_STREQ("indistinguishable", celero::comparison::ToString(celero::comparison::Verdict::Indistinguishable));
}

TEST(Comparison, IsTargetMissedAppliesTheJUnitRatioOfMinimumsRule)
{
	auto benchmark = std::make_shared<celero::Benchmark>("ComparisonTargetGroup");

	auto baselineExperiment = std::make_shared<celero::Experiment>(benchmark);
	baselineExperiment->setIsBaselineCase(true);
	baselineExperiment->setBaselineTarget(1.0);
	baselineExperiment->addProblemSpace(std::make_shared<celero::TestFixture::ExperimentValue>(0, 10));
	benchmark->setBaseline(baselineExperiment);

	auto experiment = std::make_shared<celero::Experiment>(benchmark);
	experiment->addProblemSpace(std::make_shared<celero::TestFixture::ExperimentValue>(0, 10));
	benchmark->addExperiment(experiment);

	baselineExperiment->getResult(0)->addRunTimeSample(100);
	experiment->getResult(0)->addRunTimeSample(200);

	const auto& result = *experiment->getResult(0);

	experiment->setBaselineTarget(1.5);
	EXPECT_TRUE(celero::comparison::IsTargetMissed(result));

	experiment->setBaselineTarget(2.0);
	EXPECT_FALSE(celero::comparison::IsTargetMissed(result));

	experiment->setBaselineTarget(-1.0);
	EXPECT_FALSE(celero::comparison::IsTargetMissed(result));

	experiment->setBaselineTarget(1.5);
	experiment->getResult(0)->setFailure(true);
	EXPECT_FALSE(celero::comparison::IsTargetMissed(result));

	EXPECT_FALSE(celero::comparison::IsTargetMissed(*baselineExperiment->getResult(0)));
}
