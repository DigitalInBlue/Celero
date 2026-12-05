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
#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <vector>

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
