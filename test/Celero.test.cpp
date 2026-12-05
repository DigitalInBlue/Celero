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

#include <celero/Celero.h>
#include <celero/Experiment.h>
#include <celero/ExperimentResult.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

const char* GroupNameString{"GroupName\0"};
const char* BenchmarkNameString = "BenchmarkName\0";
constexpr uint64_t Samples{0};
constexpr uint64_t Iterations{0};

// Build a class called "CeleroUserBenchmark_GroupName1_BenchmarkName1"
BENCHMARK(GroupName, BenchmarkName, Samples, Iterations){};

TEST(Celero, RegisterTest)
{
	std::shared_ptr<celero::Benchmark> benchmark;
	EXPECT_NO_THROW(benchmark = celero::RegisterTest(nullptr, nullptr, 0, 0, 0, nullptr));
	EXPECT_EQ(nullptr, benchmark);

	EXPECT_NO_THROW(benchmark = celero::RegisterTest(GroupNameString, nullptr, 0, 0, 0, nullptr));
	EXPECT_EQ(nullptr, benchmark);

	EXPECT_NO_THROW(benchmark = celero::RegisterTest(GroupNameString, BenchmarkNameString, 0, 0, 0, nullptr));
	EXPECT_NE(nullptr, benchmark);

	auto experimentFactory = std::make_shared<::celero::GenericFactory<CeleroUserBenchmark_GroupName_BenchmarkName>>();
	EXPECT_NO_THROW(benchmark = celero::RegisterTest(nullptr, nullptr, 0, 0, 0, experimentFactory));
	EXPECT_EQ(nullptr, benchmark);

	EXPECT_NO_THROW(benchmark = celero::RegisterTest(GroupNameString, nullptr, 0, 0, 0, experimentFactory));
	EXPECT_EQ(nullptr, benchmark);

	EXPECT_NO_THROW(benchmark = celero::RegisterTest(GroupNameString, BenchmarkNameString, 0, 0, 0, experimentFactory));
	EXPECT_NE(nullptr, benchmark);
}

TEST(Celero, RegisterBaseline)
{
	std::shared_ptr<celero::Benchmark> benchmark;
	EXPECT_NO_THROW(benchmark = celero::RegisterBaseline(nullptr, nullptr, 0, 0, 0, nullptr));
	EXPECT_EQ(nullptr, benchmark);

	EXPECT_NO_THROW(benchmark = celero::RegisterBaseline(GroupNameString, nullptr, 0, 0, 0, nullptr));
	EXPECT_EQ(nullptr, benchmark);

	EXPECT_NO_THROW(benchmark = celero::RegisterBaseline(GroupNameString, BenchmarkNameString, 0, 0, 0, nullptr));
	EXPECT_NE(nullptr, benchmark);

	auto experimentFactory = std::make_shared<::celero::GenericFactory<CeleroUserBenchmark_GroupName_BenchmarkName>>();
	EXPECT_NO_THROW(benchmark = celero::RegisterBaseline(nullptr, nullptr, 0, 0, 0, experimentFactory));
	EXPECT_EQ(nullptr, benchmark);

	EXPECT_NO_THROW(benchmark = celero::RegisterBaseline(GroupNameString, nullptr, 0, 0, 0, experimentFactory));
	EXPECT_EQ(nullptr, benchmark);

	EXPECT_NO_THROW(benchmark = celero::RegisterBaseline(GroupNameString, BenchmarkNameString, 0, 0, 0, experimentFactory));
	EXPECT_NE(nullptr, benchmark);
}

TEST(Celero, BuildDistribution)
{
	EXPECT_NO_THROW(celero::BuildDistribution(0, 0));

	const auto dist = celero::BuildDistribution(10, 10);
	EXPECT_EQ(size_t(10), dist.size());
}

namespace
{
	class RunCountUDM : public celero::UserDefinedMeasurementTemplate<int64_t>
	{
	public:
		std::string getName() const override
		{
			return "RunCount";
		}
	};

	class RunCountFixture : public celero::TestFixture
	{
	public:
		std::vector<std::shared_ptr<celero::UserDefinedMeasurement>> getUserDefinedMeasurements() const override
		{
			return {this->runCount};
		}

		std::shared_ptr<RunCountUDM> runCount{std::make_shared<RunCountUDM>()};
	};

	int RunCelero(std::vector<std::string> arguments)
	{
		arguments.insert(std::begin(arguments), "celero-test");

		std::vector<char*> argv;
		for(auto& argument : arguments)
		{
			argv.push_back(&argument[0]);
		}

		return celero::Run(static_cast<int>(argv.size()), argv.data());
	}

	template <uint64_t CostPerIteration>
	class SyntheticCostFixture : public celero::TestFixture
	{
	public:
		uint64_t run(uint64_t, uint64_t iterations, const celero::TestFixture::ExperimentValue* const) override
		{
			return iterations * CostPerIteration;
		}
	};

	using UnitCostFixture = SyntheticCostFixture<10>;
	using DoubleCostFixture = SyntheticCostFixture<20>;

	std::vector<std::string> SplitCsvLine(const std::string& line)
	{
		std::vector<std::string> fields;
		std::stringstream stream(line);
		std::string field;

		while(std::getline(stream, field, ','))
		{
			fields.push_back(field);
		}

		return fields;
	}

	std::vector<std::vector<std::string>> ReadCsv(const std::string& fileName)
	{
		std::vector<std::vector<std::string>> rows;
		std::ifstream stream(fileName);
		std::string line;

		while(std::getline(stream, line))
		{
			rows.push_back(SplitCsvLine(line));
		}

		return rows;
	}
} // namespace

BASELINE(CeleroRunMixedUdmGroup, Plain, 1, 1)
{
}

BENCHMARK_F(CeleroRunMixedUdmGroup, Counted, RunCountFixture, 1, 1)
{
	this->runCount->addValue(1);
}

BENCHMARK_F(CeleroRunNoBaselineGroup, Counted, RunCountFixture, 1, 1)
{
	this->runCount->addValue(1);
}

TEST(Celero, RunWritesResultTableColumnsForExperimentOnlyUserDefinedMeasurements)
{
	const auto fileName = (std::filesystem::temp_directory_path() / "celero-mixed-udm-result-table.csv").string();
	std::filesystem::remove(fileName);

	EXPECT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroRunMixedUdmGroup", "-t", fileName}));

	const auto rows = ReadCsv(fileName);
	std::filesystem::remove(fileName);

	ASSERT_EQ(size_t(3), rows.size());

	const auto& header = rows[0];
	const auto meanColumn = std::find(std::begin(header), std::end(header), "RunCount Mean");
	ASSERT_NE(std::end(header), meanColumn);
	const auto meanIndex = static_cast<size_t>(std::distance(std::begin(header), meanColumn));

	for(size_t i = 1; i < rows.size(); ++i)
	{
		const auto& row = rows[i];
		ASSERT_EQ(header.size(), row.size()) << "Row " << i << " does not match the header column count.";

		if(row[1] == "Plain")
		{
			EXPECT_TRUE(row[meanIndex].empty());
		}
		else
		{
			EXPECT_EQ("Counted", row[1]);
			EXPECT_EQ("1", row[meanIndex]);
		}
	}
}

TEST(Celero, RunListsUserDefinedMeasurementColumnsForGroupWithoutBaseline)
{
	testing::internal::CaptureStdout();
	RunCelero({"-g", "CeleroRunNoBaselineGroup"});
	const auto output = testing::internal::GetCapturedStdout();

	EXPECT_NE(std::string::npos, output.find("RunCount Mean"));
}

BASELINE(CeleroExitThrowsGroup, Plain, 1, 1)
{
}

BENCHMARK(CeleroExitThrowsGroup, Throws, 1, 1)
{
	throw std::runtime_error("Synthetic experiment failure");
}

BASELINE_F(CeleroExitTargetGroup, Reference, UnitCostFixture, 5, 1)
{
}

BENCHMARK_TEST_F(CeleroExitTargetGroup, TwiceAsSlow, DoubleCostFixture, 5, 1, 1.5)
{
}

BASELINE_F(CeleroExitTargetMetGroup, Reference, UnitCostFixture, 5, 1)
{
}

BENCHMARK_TEST_F(CeleroExitTargetMetGroup, TwiceAsSlow, DoubleCostFixture, 5, 1, 2.5)
{
}

TEST(Celero, RunReturnsExecutionFailureWhenAnExperimentThrows)
{
	EXPECT_EQ(celero::ExitCode::ExecutionFailure, RunCelero({"-g", "CeleroExitThrowsGroup"}));
}

TEST(Celero, RunReturnsTargetMissedWhenBaselineRatioExceedsTarget)
{
	EXPECT_EQ(celero::ExitCode::TargetMissed, RunCelero({"-g", "CeleroExitTargetGroup"}));
}

TEST(Celero, RunReturnsSuccessWhenBaselineRatioIsWithinTarget)
{
	EXPECT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroExitTargetMetGroup"}));
}

TEST(Celero, RunReturnsUsageErrorForUnknownGroup)
{
	EXPECT_EQ(celero::ExitCode::UsageError, RunCelero({"-g", "CeleroGroupThatIsNotRegistered"}));
}

TEST(Celero, RunReturnsExecutionFailureForGroupWithoutBaseline)
{
	EXPECT_EQ(celero::ExitCode::ExecutionFailure, RunCelero({"-g", "CeleroRunNoBaselineGroup"}));
}

TEST(Celero, RunReturnsSuccessForList)
{
	EXPECT_EQ(celero::ExitCode::Success, RunCelero({"--list"}));
}

TEST(Celero, RunStatusIsResetBetweenRuns)
{
	EXPECT_EQ(celero::ExitCode::ExecutionFailure, RunCelero({"-g", "CeleroExitThrowsGroup"}));
	EXPECT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroExitTargetMetGroup"}));
}

BASELINE_F(CeleroVerdictSlowerGroup, Reference, UnitCostFixture, 30, 1)
{
}

BENCHMARK_F(CeleroVerdictSlowerGroup, TwiceAsSlow, DoubleCostFixture, 30, 1)
{
}

BASELINE_F(CeleroVerdictFasterGroup, Reference, DoubleCostFixture, 30, 1)
{
}

BENCHMARK_F(CeleroVerdictFasterGroup, TwiceAsFast, UnitCostFixture, 30, 1)
{
}

TEST(Celero, RunReturnsSuccessForSlowerExperimentByDefault)
{
	EXPECT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroVerdictSlowerGroup"}));
}

TEST(Celero, RunReturnsSlowerThanBaselineWithFailOnSlower)
{
	EXPECT_EQ(celero::ExitCode::SlowerThanBaseline, RunCelero({"-g", "CeleroVerdictSlowerGroup", "--failOnSlower"}));
}

TEST(Celero, RunReturnsSuccessForFasterExperimentWithFailOnSlower)
{
	EXPECT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroVerdictFasterGroup", "--failOnSlower"}));
}

TEST(Celero, RunTreatsSlowerExperimentAsIndistinguishableWhenAlphaIsZero)
{
	EXPECT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroVerdictSlowerGroup", "--failOnSlower", "--alpha", "0"}));
}

TEST(Celero, RunReturnsUsageErrorForAlphaOutsideUnitInterval)
{
	EXPECT_EQ(celero::ExitCode::UsageError, RunCelero({"-g", "CeleroVerdictSlowerGroup", "--alpha", "1.5"}));
}

TEST(Celero, RunPrefersTargetMissedOverSlowerThanBaseline)
{
	EXPECT_EQ(celero::ExitCode::TargetMissed, RunCelero({"-g", "CeleroExitTargetGroup", "--failOnSlower"}));
}

namespace
{
	std::string ReadFile(const std::string& fileName)
	{
		std::ifstream stream(fileName);
		std::stringstream contents;
		contents << stream.rdbuf();
		return contents.str();
	}

	std::string TemporaryFileName(const std::string& name)
	{
		const auto fileName = (std::filesystem::temp_directory_path() / name).string();
		std::filesystem::remove(fileName);
		return fileName;
	}
} // namespace

BASELINE_F(CeleroVerdictEqualGroup, Reference, UnitCostFixture, 30, 1)
{
}

BENCHMARK_F(CeleroVerdictEqualGroup, SameCost, UnitCostFixture, 30, 1)
{
}

TEST(Celero, RunWritesJsonForFailedExperiment)
{
	const auto fileName = TemporaryFileName("celero-json-failed.json");

	EXPECT_EQ(celero::ExitCode::ExecutionFailure, RunCelero({"-g", "CeleroExitThrowsGroup", "--json", fileName, "--label", "rev-a"}));

	const auto json = ReadFile(fileName);
	std::filesystem::remove(fileName);

	EXPECT_NE(std::string::npos, json.find("\"exitCode\": 2"));
	EXPECT_NE(std::string::npos, json.find("\"failure\": true"));
	EXPECT_NE(std::string::npos, json.find("\"verdict\": \"failed\""));
	EXPECT_NE(std::string::npos, json.find("\"label\": \"rev-a\""));
	EXPECT_NE(std::string::npos, json.find("\"benchmarkBuildType\": \"unknown\""));
}

TEST(Celero, RunWritesJsonVerdictsForEachExperiment)
{
	const auto fileName = TemporaryFileName("celero-json-verdicts.json");

	EXPECT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroVerdictEqualGroup", "--json", fileName}));
	const auto equal = ReadFile(fileName);

	EXPECT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroVerdictFasterGroup", "--json", fileName}));
	const auto faster = ReadFile(fileName);
	std::filesystem::remove(fileName);

	EXPECT_NE(std::string::npos, equal.find("\"verdict\": \"indistinguishable\""));
	EXPECT_NE(std::string::npos, equal.find("\"verdict\": \"baseline\""));
	EXPECT_NE(std::string::npos, faster.find("\"verdict\": \"faster\""));
	EXPECT_NE(std::string::npos, faster.find("\"ratioOfMedians\": 0.5"));
}

TEST(Celero, RunWritesJsonForUnknownGroup)
{
	const auto fileName = TemporaryFileName("celero-json-unknown-group.json");

	EXPECT_EQ(celero::ExitCode::UsageError, RunCelero({"-g", "CeleroGroupThatIsNotRegistered", "--json", fileName}));

	const auto json = ReadFile(fileName);
	std::filesystem::remove(fileName);

	EXPECT_NE(std::string::npos, json.find("\"exitCode\": 1"));
	EXPECT_NE(std::string::npos, json.find("\"results\": []"));
}

TEST(Celero, RunWritesOnlyJsonToStandardOutputForDash)
{
	testing::internal::CaptureStdout();
	const auto exitCode = RunCelero({"-g", "CeleroVerdictSlowerGroup", "--json", "-"});
	const auto output = testing::internal::GetCapturedStdout();

	EXPECT_EQ(celero::ExitCode::Success, exitCode);
	ASSERT_FALSE(output.empty());
	EXPECT_EQ('{', output.front());
	EXPECT_EQ("}\n", output.substr(output.size() - 2));
	EXPECT_NE(std::string::npos, output.find("\"verdict\": \"slower\""));
	EXPECT_EQ(std::string::npos, output.find("Completed in"));
}
