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

#include <celero/Comparison.h>
#include <celero/ExperimentResult.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>

using namespace celero;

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
