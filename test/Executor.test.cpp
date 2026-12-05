///
/// \author	John Farrier
///
/// \copyright Copyright 2019 John Farrier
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
#include <celero/Executor.h>
#include <celero/Experiment.h>
#include <celero/ExperimentResult.h>
#include <celero/GenericFactory.h>
#include <celero/TestFixture.h>
#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace
{
	class SyntheticCostFixture : public celero::TestFixture
	{
	public:
		uint64_t run(uint64_t, uint64_t iterations, const celero::TestFixture::ExperimentValue* const experimentValue) override
		{
			const auto costPerIteration =
				((experimentValue != nullptr) && (experimentValue->Value > 0)) ? static_cast<uint64_t>(experimentValue->Value) : uint64_t{1};
			return iterations * costPerIteration;
		}
	};

	class AutomaticIterationsFixture : public SyntheticCostFixture
	{
	public:
		std::vector<std::shared_ptr<celero::TestFixture::ExperimentValue>> getExperimentValues() const override
		{
			return {std::make_shared<celero::TestFixture::ExperimentValue>(1, 0), std::make_shared<celero::TestFixture::ExperimentValue>(256, 0),
					std::make_shared<celero::TestFixture::ExperimentValue>(1024, 0)};
		}
	};

	class ExplicitFirstValueIterationsFixture : public SyntheticCostFixture
	{
	public:
		std::vector<std::shared_ptr<celero::TestFixture::ExperimentValue>> getExperimentValues() const override
		{
			return {std::make_shared<celero::TestFixture::ExperimentValue>(1, 7), std::make_shared<celero::TestFixture::ExperimentValue>(256, 0)};
		}
	};

	template <typename T>
	std::shared_ptr<celero::Experiment> MakeExperiment(const std::shared_ptr<celero::Benchmark>& benchmark, const std::string& name, uint64_t samples,
													   uint64_t iterations, bool isBaseline)
	{
		auto experiment = std::make_shared<celero::Experiment>(benchmark, name, samples, iterations, 1, 1.0);
		experiment->setIsBaselineCase(isBaseline);
		experiment->setFactory(std::make_shared<celero::GenericFactory<T>>());
		return experiment;
	}

	void ExpectCalibratedResults(const std::shared_ptr<celero::Experiment>& experiment)
	{
		for(size_t i = 0; i < experiment->getResultSize(); ++i)
		{
			const auto result = experiment->getResult(i);
			SCOPED_TRACE("problem space value " + std::to_string(result->getProblemSpaceValue()));

			EXPECT_FALSE(result->getFailure());
			EXPECT_TRUE(result->getComplete());
			EXPECT_GT(result->getProblemSpaceIterations(), uint64_t{0});
			EXPECT_GT(result->getUsPerCall(), 0.0);
		}
	}
} // namespace

TEST(ExecutorCalibration, RunBenchmarkWithAutomaticSamplesAndIterationsCalibratesEveryProblemSpaceValue)
{
	auto benchmark = std::make_shared<celero::Benchmark>("CalibrateAutomaticBenchmark");
	auto baseline = MakeExperiment<AutomaticIterationsFixture>(benchmark, "baseline", 0, 0, true);
	auto experiment = MakeExperiment<AutomaticIterationsFixture>(benchmark, "experiment", 0, 0, false);
	benchmark->setBaseline(baseline);
	benchmark->addExperiment(experiment);

	celero::executor::Run(benchmark);
	ASSERT_EQ(size_t{3}, baseline->getResultSize());
	ASSERT_EQ(size_t{3}, experiment->getResultSize());

	EXPECT_GT(baseline->getSamples(), uint64_t{0});
	EXPECT_GT(experiment->getSamples(), uint64_t{0});

	ExpectCalibratedResults(baseline);
	ExpectCalibratedResults(experiment);

	for(size_t i = 0; i < experiment->getResultSize(); ++i)
	{
		EXPECT_GT(experiment->getResult(i)->getBaselineMeasurement(), 0.0);
	}
}

TEST(ExecutorCalibration, RunBaselineCalibratesIterationsForEveryProblemSpaceValue)
{
	auto benchmark = std::make_shared<celero::Benchmark>("CalibrateBaselineValues");
	auto baseline = MakeExperiment<AutomaticIterationsFixture>(benchmark, "baseline", 1, 0, true);
	benchmark->setBaseline(baseline);

	ASSERT_TRUE(celero::executor::RunBaseline(benchmark));
	ASSERT_EQ(size_t{3}, baseline->getResultSize());

	ExpectCalibratedResults(baseline);
}

TEST(ExecutorCalibration, RunCalibratesIterationsForEveryProblemSpaceValueOfAnExperiment)
{
	auto benchmark = std::make_shared<celero::Benchmark>("CalibrateExperimentValues");
	auto baseline = MakeExperiment<AutomaticIterationsFixture>(benchmark, "baseline", 1, 0, true);
	auto experiment = MakeExperiment<AutomaticIterationsFixture>(benchmark, "experiment", 1, 0, false);
	benchmark->setBaseline(baseline);
	benchmark->addExperiment(experiment);

	celero::executor::Run(experiment);
	ASSERT_EQ(size_t{3}, experiment->getResultSize());

	ExpectCalibratedResults(baseline);
	ExpectCalibratedResults(experiment);

	for(size_t i = 0; i < experiment->getResultSize(); ++i)
	{
		EXPECT_GT(experiment->getResult(i)->getBaselineMeasurement(), 0.0);
	}
}

TEST(ExecutorCalibration, CalibratedIterationsDecreaseAsProblemSpaceCostIncreases)
{
	auto benchmark = std::make_shared<celero::Benchmark>("CalibrateByCost");
	auto baseline = MakeExperiment<AutomaticIterationsFixture>(benchmark, "baseline", 1, 0, true);
	benchmark->setBaseline(baseline);

	ASSERT_TRUE(celero::executor::RunBaseline(benchmark));
	ASSERT_EQ(size_t{3}, baseline->getResultSize());

	const auto cheapestIterations = baseline->getResult(0)->getProblemSpaceIterations();
	const auto costliestIterations = baseline->getResult(2)->getProblemSpaceIterations();

	EXPECT_GT(costliestIterations, uint64_t{0});
	EXPECT_GT(cheapestIterations, costliestIterations);
}

TEST(ExecutorCalibration, RunBaselineCalibratesIterationsWithoutProblemSpaceValues)
{
	auto benchmark = std::make_shared<celero::Benchmark>("CalibrateNoValues");
	auto baseline = MakeExperiment<SyntheticCostFixture>(benchmark, "baseline", 1, 0, true);
	benchmark->setBaseline(baseline);

	ASSERT_TRUE(celero::executor::RunBaseline(benchmark));
	ASSERT_EQ(size_t{1}, baseline->getResultSize());

	ExpectCalibratedResults(baseline);
}

TEST(ExecutorCalibration, RunBaselinePreservesExplicitProblemSpaceIterations)
{
	auto benchmark = std::make_shared<celero::Benchmark>("PreserveValueIterations");
	auto baseline = MakeExperiment<ExplicitFirstValueIterationsFixture>(benchmark, "baseline", 1, 0, true);
	benchmark->setBaseline(baseline);

	ASSERT_TRUE(celero::executor::RunBaseline(benchmark));
	ASSERT_EQ(size_t{2}, baseline->getResultSize());

	EXPECT_EQ(uint64_t{7}, baseline->getResult(0)->getProblemSpaceIterations());
	ExpectCalibratedResults(baseline);
}

TEST(ExecutorCalibration, RunBaselinePreservesExplicitExperimentIterationsWhenSamplesAreAutomatic)
{
	auto benchmark = std::make_shared<celero::Benchmark>("PreserveExperimentIterations");
	auto baseline = MakeExperiment<AutomaticIterationsFixture>(benchmark, "baseline", 0, 11, true);
	benchmark->setBaseline(baseline);

	ASSERT_TRUE(celero::executor::RunBaseline(benchmark));
	ASSERT_EQ(size_t{3}, baseline->getResultSize());

	EXPECT_GT(baseline->getSamples(), uint64_t{0});

	for(size_t i = 0; i < baseline->getResultSize(); ++i)
	{
		EXPECT_EQ(uint64_t{11}, baseline->getResult(i)->getProblemSpaceIterations());
	}

	ExpectCalibratedResults(baseline);
}

TEST(Executor, RunAll)
{
	EXPECT_NO_THROW(celero::executor::RunAll());
}

TEST(Executor, RunAllBaselines)
{
	EXPECT_NO_THROW(celero::executor::RunAllBaselines());
}

TEST(Executor, RunBaseline)
{
	EXPECT_NO_THROW(celero::executor::RunBaseline(nullptr));
}

TEST(Executor, RunAllExperiments)
{
	EXPECT_NO_THROW(celero::executor::RunAllExperiments());
}

TEST(Executor, RunExperiments)
{
	EXPECT_NO_THROW(celero::executor::RunExperiments(nullptr));
}

TEST(Executor, Run_Benchmark)
{
	std::shared_ptr<celero::Benchmark> x;
	EXPECT_NO_THROW(celero::executor::Run(x));

	x = std::make_shared<celero::Benchmark>();
	EXPECT_NO_THROW(celero::executor::Run(x));
}

TEST(Executor, Run_Experiment)
{
	std::shared_ptr<celero::Experiment> x;
	EXPECT_NO_THROW(celero::executor::Run(x));
}

TEST(Executor, Run_ExperimentWithoutBaselineIsSkipped)
{
	auto benchmark = std::make_shared<celero::Benchmark>("ExecutorNoBaselineGroup");
	auto experiment = std::make_shared<celero::Experiment>(benchmark);
	experiment->setName("Only");
	experiment->setSamples(1);
	experiment->setIterations(1);
	experiment->setFactory(std::make_shared<celero::GenericFactory<SyntheticCostFixture>>());
	benchmark->addExperiment(experiment);

	EXPECT_NO_THROW(celero::executor::Run(experiment));
	EXPECT_EQ(uint64_t(0), experiment->getTotalRunTime());
}

TEST(Executor, Run_String)
{
	EXPECT_NO_THROW(celero::executor::Run(std::string()));
	EXPECT_NO_THROW(celero::executor::Run(std::string("")));
	EXPECT_NO_THROW(celero::executor::Run(std::string("Foo")));
}

TEST(Executor, Run_String2)
{
	EXPECT_NO_THROW(celero::executor::Run(std::string(), std::string()));
	EXPECT_NO_THROW(celero::executor::Run(std::string(""), std::string()));
	EXPECT_NO_THROW(celero::executor::Run(std::string("Foo"), std::string()));

	EXPECT_NO_THROW(celero::executor::Run(std::string(), std::string("")));
	EXPECT_NO_THROW(celero::executor::Run(std::string(""), std::string("")));
	EXPECT_NO_THROW(celero::executor::Run(std::string("Foo"), std::string("")));

	EXPECT_NO_THROW(celero::executor::Run(std::string(), std::string("Foo")));
	EXPECT_NO_THROW(celero::executor::Run(std::string(""), std::string("Foo")));
	EXPECT_NO_THROW(celero::executor::Run(std::string("Foo"), std::string("Foo")));
}
