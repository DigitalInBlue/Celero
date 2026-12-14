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

#include <celero/Archive.h>
#include <celero/Benchmark.h>
#include <celero/Callbacks.h>
#include <celero/Celero.h>
#include <celero/Executor.h>
#include <celero/Experiment.h>
#include <celero/ExperimentResult.h>
#include <celero/GenericFactory.h>
#include <celero/TestVector.h>
#include <gtest/gtest.h>

#ifdef CELERO_STATIC
#include <celero/JUnit.h>
#endif

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
	std::string TestOutputFileName(const std::string& name)
	{
		const auto fileName = (std::filesystem::current_path() / name).string();
		std::filesystem::remove(fileName);
		return fileName;
	}
} // namespace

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
	const auto fileName = TestOutputFileName("celero-mixed-udm-result-table.csv");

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
} // namespace

BASELINE_F(CeleroVerdictEqualGroup, Reference, UnitCostFixture, 30, 1)
{
}

BENCHMARK_F(CeleroVerdictEqualGroup, SameCost, UnitCostFixture, 30, 1)
{
}

TEST(Celero, RunWritesJsonForFailedExperiment)
{
	const auto fileName = TestOutputFileName("celero-json-failed.json");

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
	const auto fileName = TestOutputFileName("celero-json-verdicts.json");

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
	const auto fileName = TestOutputFileName("celero-json-unknown-group.json");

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

namespace
{
	bool LifecycleExperimentThrows{false};
	uint64_t LifecycleCallbackCount{0};
	uint64_t AlternatingCostCalls{0};

	template <uint64_t CostPerIteration>
	class AlternatingCostFixture : public celero::TestFixture
	{
	public:
		uint64_t run(uint64_t, uint64_t iterations, const celero::TestFixture::ExperimentValue* const) override
		{
			return iterations * CostPerIteration + (AlternatingCostCalls++ % 2);
		}
	};

	using AlternatingUnitCostFixture = AlternatingCostFixture<10>;
	using AlternatingDoubleCostFixture = AlternatingCostFixture<20>;

	class ProblemSpaceCostFixture : public celero::TestFixture
	{
	public:
		std::vector<std::shared_ptr<celero::TestFixture::ExperimentValue>> getExperimentValues() const override
		{
			return {std::make_shared<celero::TestFixture::ExperimentValue>(1, 1), std::make_shared<celero::TestFixture::ExperimentValue>(2, 1)};
		}

		uint64_t run(uint64_t, uint64_t iterations, const celero::TestFixture::ExperimentValue* const experimentValue) override
		{
			const auto value = (experimentValue != nullptr) ? static_cast<uint64_t>(experimentValue->Value) : uint64_t{1};
			return iterations * 10 * value;
		}
	};

	class ToggledProblemSpaceCostFixture : public ProblemSpaceCostFixture
	{
	public:
		uint64_t run(uint64_t threads, uint64_t iterations, const celero::TestFixture::ExperimentValue* const experimentValue) override
		{
			if(LifecycleExperimentThrows == true)
			{
				throw std::runtime_error("Synthetic lifecycle failure");
			}

			return 2 * ProblemSpaceCostFixture::run(threads, iterations, experimentValue);
		}
	};

	class LifecycleThrowsResetter
	{
	public:
		LifecycleThrowsResetter() = default;
		LifecycleThrowsResetter(const LifecycleThrowsResetter&) = delete;
		LifecycleThrowsResetter& operator=(const LifecycleThrowsResetter&) = delete;

		~LifecycleThrowsResetter()
		{
			LifecycleExperimentThrows = false;
		}
	};

	class CatchExceptionsRestorer
	{
	public:
		CatchExceptionsRestorer() = default;
		CatchExceptionsRestorer(const CatchExceptionsRestorer&) = delete;
		CatchExceptionsRestorer& operator=(const CatchExceptionsRestorer&) = delete;

		~CatchExceptionsRestorer()
		{
			LifecycleExperimentThrows = false;
			RunCelero({"-g", "CeleroLifecycleGroup", "-e", "1"});
		}
	};

	std::string LifecycleFileName(const std::string& name)
	{
		return TestOutputFileName("celero-lifecycle-" + name);
	}

	std::string ReadBinaryFile(const std::string& fileName)
	{
		std::ifstream stream(fileName, std::ios::binary);
		return std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
	}

	size_t CountOccurrences(const std::string& text, const std::string& needle)
	{
		size_t count = 0;

		for(auto position = text.find(needle); position != std::string::npos; position = text.find(needle, position + needle.size()))
		{
			++count;
		}

		return count;
	}

	struct JUnitSuite
	{
		std::string name;
		size_t tests{0};
		size_t failures{0};
		size_t errors{0};
	};

	std::vector<JUnitSuite> ReadJUnitSuites(const std::string& xml)
	{
		static const std::regex pattern(R"re(<testsuite errors="(\d+)" tests="(\d+)" time="[^"]*" failures="(\d+)" name="([^"]*)">)re");
		std::vector<JUnitSuite> suites;

		for(auto i = std::sregex_iterator(xml.begin(), xml.end(), pattern); i != std::sregex_iterator(); ++i)
		{
			JUnitSuite suite;
			suite.errors = std::stoul((*i)[1].str());
			suite.tests = std::stoul((*i)[2].str());
			suite.failures = std::stoul((*i)[3].str());
			suite.name = (*i)[4].str();
			suites.push_back(suite);
		}

		return suites;
	}

	std::vector<std::pair<std::string, std::string>> ReadJUnitTestcases(const std::string& xml)
	{
		static const std::regex pattern(R"re(<testcase time="[^"]*" name="([^"]*)"(/>|>[\s\S]*?</testcase>))re");
		std::vector<std::pair<std::string, std::string>> testcases;

		for(auto i = std::sregex_iterator(xml.begin(), xml.end(), pattern); i != std::sregex_iterator(); ++i)
		{
			testcases.emplace_back((*i)[1].str(), (*i)[0].str());
		}

		return testcases;
	}

	std::string ExperimentNameOf(const std::string& testcaseName)
	{
		return testcaseName.substr(0, testcaseName.find('#'));
	}

	std::multiset<std::string> JUnitExperimentNames(const std::string& xml)
	{
		std::multiset<std::string> names;

		for(const auto& testcase : ReadJUnitTestcases(xml))
		{
			names.insert(ExperimentNameOf(testcase.first));
		}

		return names;
	}

	std::multiset<std::string> CsvIdentities(const std::vector<std::vector<std::string>>& rows)
	{
		std::multiset<std::string> identities;

		for(size_t i = 1; i < rows.size(); ++i)
		{
			identities.insert(rows[i].at(0) + "." + rows[i].at(1));
		}

		return identities;
	}

	std::map<std::string, std::string> ArchiveTotalSamples(const std::string& fileName)
	{
		std::map<std::string, std::string> totals;
		const auto rows = ReadCsv(fileName);

		for(size_t i = 1; i < rows.size(); ++i)
		{
			const auto key = rows[i].at(0) + "." + rows[i].at(1) + "#" + rows[i].at(3);
			EXPECT_EQ(size_t{0}, totals.count(key)) << "Duplicate archive entry " << key;
			totals[key] = rows[i].at(6);
		}

		return totals;
	}

	std::multiset<std::string> ArchiveExperimentNames(const std::map<std::string, std::string>& totals)
	{
		std::multiset<std::string> names;

		for(const auto& entry : totals)
		{
			names.insert(entry.first.substr(0, entry.first.find('#')));
		}

		return names;
	}

	std::shared_ptr<celero::Benchmark> MakeLocalBenchmark(const std::string& name)
	{
		auto benchmark = std::make_shared<celero::Benchmark>(name);

		auto baseline = std::make_shared<celero::Experiment>(benchmark, "LocalReference", 2, 1, 1, 0.0);
		baseline->setIsBaselineCase(true);
		baseline->setFactory(std::make_shared<celero::GenericFactory<UnitCostFixture>>());

		auto experiment = std::make_shared<celero::Experiment>(benchmark, "LocalDoubled", 2, 1, 1, 0.0);
		experiment->setFactory(std::make_shared<celero::GenericFactory<DoubleCostFixture>>());

		benchmark->setBaseline(baseline);
		benchmark->addExperiment(experiment);
		return benchmark;
	}

	void RunLocalBenchmark(const std::string& name)
	{
		auto benchmark = MakeLocalBenchmark(name);
		celero::executor::Run(benchmark);
		ASSERT_EQ(size_t{1}, benchmark->getBaseline()->getResultSize());
		ASSERT_FALSE(benchmark->getBaseline()->getResult(0)->getFailure());
	}

	void RegisterLifecycleCallbackOnce()
	{
		static const bool registered = []()
		{
			celero::AddExperimentResultCompleteFunction(
				[](std::shared_ptr<celero::ExperimentResult> x)
				{
					if(x != nullptr)
					{
						++LifecycleCallbackCount;
					}
				});
			return true;
		}();

		EXPECT_TRUE(registered);
	}

	void ExpectFreshProblemSpaceResults(const std::shared_ptr<celero::Experiment>& experiment, uint64_t expectedTotalRunTime)
	{
		ASSERT_NE(nullptr, experiment);
		ASSERT_EQ(size_t{2}, experiment->getResultSize());

		std::set<int64_t> values;
		uint64_t sampleTotal = 0;

		for(size_t i = 0; i < experiment->getResultSize(); ++i)
		{
			const auto result = experiment->getResult(i);
			SCOPED_TRACE(experiment->getName() + " problem space value " + std::to_string(result->getProblemSpaceValue()));

			values.insert(result->getProblemSpaceValue());
			EXPECT_FALSE(result->getFailure());
			EXPECT_TRUE(result->getComplete());
			EXPECT_EQ(size_t{4}, result->getRunTimeSamples().size());

			for(const auto sample : result->getRunTimeSamples())
			{
				sampleTotal += static_cast<uint64_t>(sample);
			}
		}

		EXPECT_EQ((std::set<int64_t>{1, 2}), values);
		EXPECT_EQ(expectedTotalRunTime, sampleTotal);
		EXPECT_EQ(expectedTotalRunTime, experiment->getTotalRunTime());
	}
} // namespace

BASELINE_F(CeleroLifecycleGroup, Reference, AlternatingUnitCostFixture, 3, 1)
{
}

BENCHMARK_F(CeleroLifecycleGroup, Doubled, AlternatingDoubleCostFixture, 3, 1)
{
}

BASELINE_F(CeleroLifecycleOtherGroup, OtherReference, AlternatingUnitCostFixture, 3, 1)
{
}

BENCHMARK_F(CeleroLifecycleOtherGroup, OtherDoubled, AlternatingDoubleCostFixture, 3, 1)
{
}

BASELINE_F(CeleroLifecycleProblemSpaceGroup, Reference, ProblemSpaceCostFixture, 4, 1)
{
}

BENCHMARK_F(CeleroLifecycleProblemSpaceGroup, Toggled, ToggledProblemSpaceCostFixture, 4, 1)
{
}

BASELINE_F(CeleroLifecycleTargetThrowsGroup, Reference, UnitCostFixture, 1, 1)
{
}

BENCHMARK_TEST(CeleroLifecycleTargetThrowsGroup, Throws, 1, 1, 1.5)
{
	throw std::runtime_error("Synthetic experiment failure with a target");
}

TEST(CeleroLifecycle, RepeatedRunsWriteEachResultOnceToEveryOutput)
{
	const auto csv = LifecycleFileName("repeated.csv");
	const auto xml = LifecycleFileName("repeated.xml");
	const auto json = LifecycleFileName("repeated.json");
	const auto archive = LifecycleFileName("repeated-archive.csv");
	const std::multiset<std::string> expectedCsv{"CeleroLifecycleGroup.Doubled", "CeleroLifecycleGroup.Reference"};
	const std::multiset<std::string> expectedNames{"Doubled", "Reference"};

	for(int run = 1; run <= 3; ++run)
	{
		SCOPED_TRACE("run " + std::to_string(run));

		EXPECT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroLifecycleGroup", "-t", csv, "-j", xml, "--json", json, "-a", archive}));

		const auto rows = ReadCsv(csv);
		ASSERT_EQ(size_t{3}, rows.size());
		EXPECT_EQ("Group", rows[0].at(0));
		EXPECT_EQ(expectedCsv, CsvIdentities(rows));

		const auto report = ReadFile(xml);
		const auto suites = ReadJUnitSuites(report);
		ASSERT_EQ(size_t{1}, suites.size());
		EXPECT_EQ("CeleroLifecycleGroup", suites[0].name);
		EXPECT_EQ(size_t{2}, suites[0].tests);
		EXPECT_EQ(size_t{0}, suites[0].failures);
		EXPECT_EQ(size_t{0}, suites[0].errors);
		EXPECT_EQ(expectedNames, JUnitExperimentNames(report));

		const auto document = ReadFile(json);
		EXPECT_EQ(size_t{2}, CountOccurrences(document, "\"isBaseline\": "));
		EXPECT_NE(std::string::npos, document.find("\"results\": 2"));

		const auto totals = ArchiveTotalSamples(archive);
		EXPECT_EQ(expectedCsv, ArchiveExperimentNames(totals));

		for(const auto& entry : totals)
		{
			EXPECT_EQ(std::to_string(run), entry.second) << entry.first << "\n" << ReadFile(archive);
		}
	}

	std::filesystem::remove(csv);
	std::filesystem::remove(xml);
	std::filesystem::remove(json);
	std::filesystem::remove(archive);
}

TEST(CeleroLifecycle, RepeatedRunsOfRegisteredExperimentsProduceFreshResults)
{
	const LifecycleThrowsResetter resetter;
	const auto benchmark = celero::TestVector::Instance()["CeleroLifecycleProblemSpaceGroup"];
	ASSERT_NE(nullptr, benchmark);
	const auto baseline = benchmark->getBaseline();
	const auto experiment = benchmark->getExperiment("Toggled");
	ASSERT_NE(nullptr, baseline);
	ASSERT_NE(nullptr, experiment);

	LifecycleExperimentThrows = true;
	EXPECT_EQ(celero::ExitCode::ExecutionFailure, RunCelero({"-g", "CeleroLifecycleProblemSpaceGroup"}));
	ASSERT_EQ(size_t{2}, experiment->getResultSize());
	EXPECT_TRUE(experiment->getResult(0)->getFailure());
	EXPECT_TRUE(experiment->getResult(1)->getFailure());
	LifecycleExperimentThrows = false;

	for(int run = 1; run <= 2; ++run)
	{
		SCOPED_TRACE("successful run " + std::to_string(run));

		EXPECT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroLifecycleProblemSpaceGroup"}));

		ExpectFreshProblemSpaceResults(baseline, 4 * (10 + 20));
		ExpectFreshProblemSpaceResults(experiment, 4 * (20 + 40));

		std::set<std::string> identities;

		for(const auto& owner : {baseline, experiment})
		{
			for(size_t i = 0; i < owner->getResultSize(); ++i)
			{
				identities.insert(owner->getName() + "#" + std::to_string(owner->getResult(i)->getProblemSpaceValue()));
			}
		}

		EXPECT_EQ(size_t{4}, identities.size());
	}
}

TEST(CeleroLifecycle, JUnitReportExcludesResultsFromDestroyedLocalExperiments)
{
	const auto first = LifecycleFileName("destruction-first.xml");
	const auto second = LifecycleFileName("destruction-second.xml");

	ASSERT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroLifecycleGroup", "-j", first}));
	const auto firstReport = ReadBinaryFile(first);
	ASSERT_EQ(size_t{2}, ReadJUnitTestcases(firstReport).size());

	RunLocalBenchmark("CeleroLifecycleLocalGraphA");
	EXPECT_EQ(firstReport, ReadBinaryFile(first));

	RunLocalBenchmark("CeleroLifecycleLocalGraphB");
	EXPECT_EQ(firstReport, ReadBinaryFile(first));

	ASSERT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroLifecycleGroup", "-j", second}));
	const auto secondReport = ReadFile(second);
	const auto suites = ReadJUnitSuites(secondReport);
	ASSERT_EQ(size_t{1}, suites.size());
	EXPECT_EQ("CeleroLifecycleGroup", suites[0].name);
	EXPECT_EQ(size_t{2}, suites[0].tests);
	EXPECT_EQ((std::multiset<std::string>{"Doubled", "Reference"}), JUnitExperimentNames(secondReport));
	EXPECT_EQ(std::string::npos, secondReport.find("Local"));
	EXPECT_EQ(firstReport, ReadBinaryFile(first));

	std::filesystem::remove(first);
	std::filesystem::remove(second);
}

#ifdef CELERO_STATIC
TEST(CeleroLifecycle, JUnitReportKeepsValuesOfResultsWhoseExperimentWasDestroyed)
{
	const auto fileName = LifecycleFileName("direct.xml");
	auto& report = celero::JUnit::Instance();
	report.setFileName(fileName);

	{
		auto benchmark = MakeLocalBenchmark("CeleroLifecycleDirectGraph");
		celero::executor::Run(benchmark);
		report.add(benchmark->getBaseline()->getResult(0));
	}

	report.save();
	const auto afterDestruction = ReadFile(fileName);
	const auto firstTestcases = ReadJUnitTestcases(afterDestruction);
	ASSERT_EQ(size_t{1}, firstTestcases.size());
	EXPECT_EQ("LocalReference", ExperimentNameOf(firstTestcases[0].first));

	{
		auto benchmark = MakeLocalBenchmark("CeleroLifecycleDirectGraph");
		celero::executor::Run(benchmark);
		report.add(benchmark->getExperiment(0)->getResult(0));
	}

	report.save();
	const auto combined = ReadFile(fileName);
	const auto suites = ReadJUnitSuites(combined);
	ASSERT_EQ(size_t{1}, suites.size());
	EXPECT_EQ("CeleroLifecycleDirectGraph", suites[0].name);
	EXPECT_EQ(size_t{2}, suites[0].tests);

	const auto testcases = ReadJUnitTestcases(combined);
	ASSERT_EQ(size_t{2}, testcases.size());
	EXPECT_EQ(firstTestcases[0], testcases[0]);
	EXPECT_EQ("LocalDoubled", ExperimentNameOf(testcases[1].first));

	report.setFileName(fileName);
	report.save();
	EXPECT_TRUE(ReadJUnitTestcases(ReadFile(fileName)).empty());

	std::filesystem::remove(fileName);
}
#endif

TEST(CeleroLifecycle, LaterRunsDoNotWriteToOutputsSelectedByEarlierRuns)
{
	const auto csvA = LifecycleFileName("isolation-a.csv");
	const auto xmlA = LifecycleFileName("isolation-a.xml");
	const auto archiveA = LifecycleFileName("isolation-a-archive.csv");
	const auto csvB = LifecycleFileName("isolation-b.csv");
	const auto xmlB = LifecycleFileName("isolation-b.xml");
	const auto archiveB = LifecycleFileName("isolation-b-archive.csv");

	ASSERT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroLifecycleGroup", "-t", csvA, "-j", xmlA, "-a", archiveA}));
	const auto csvAContents = ReadBinaryFile(csvA);
	const auto xmlAContents = ReadBinaryFile(xmlA);
	const auto archiveAContents = ReadBinaryFile(archiveA);
	ASSERT_FALSE(csvAContents.empty());
	ASSERT_FALSE(xmlAContents.empty());
	ASSERT_FALSE(archiveAContents.empty());

	EXPECT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroLifecycleOtherGroup"}));
	EXPECT_EQ(csvAContents, ReadBinaryFile(csvA));
	EXPECT_EQ(xmlAContents, ReadBinaryFile(xmlA));
	EXPECT_EQ(archiveAContents, ReadBinaryFile(archiveA));

	EXPECT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroLifecycleOtherGroup", "-t", csvB, "-j", xmlB, "-a", archiveB}));
	EXPECT_EQ(csvAContents, ReadBinaryFile(csvA));
	EXPECT_EQ(xmlAContents, ReadBinaryFile(xmlA));
	EXPECT_EQ(archiveAContents, ReadBinaryFile(archiveA));

	const std::multiset<std::string> otherIdentities{"CeleroLifecycleOtherGroup.OtherDoubled", "CeleroLifecycleOtherGroup.OtherReference"};
	const std::multiset<std::string> otherNames{"OtherDoubled", "OtherReference"};
	const std::multiset<std::string> groupIdentities{"CeleroLifecycleGroup.Doubled", "CeleroLifecycleGroup.Reference"};

	EXPECT_EQ(otherIdentities, CsvIdentities(ReadCsv(csvB)));
	const auto suitesB = ReadJUnitSuites(ReadFile(xmlB));
	ASSERT_EQ(size_t{1}, suitesB.size());
	EXPECT_EQ("CeleroLifecycleOtherGroup", suitesB[0].name);
	EXPECT_EQ(size_t{2}, suitesB[0].tests);
	EXPECT_EQ(otherNames, JUnitExperimentNames(ReadFile(xmlB)));

	const auto totalsB = ArchiveTotalSamples(archiveB);
	EXPECT_EQ(otherIdentities, ArchiveExperimentNames(totalsB));

	for(const auto& entry : totalsB)
	{
		EXPECT_EQ("1", entry.second) << entry.first << "\n" << ReadFile(archiveB);
	}

	EXPECT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroLifecycleGroup", "-a", archiveA}));
	const auto totalsA = ArchiveTotalSamples(archiveA);
	EXPECT_EQ(groupIdentities, ArchiveExperimentNames(totalsA));

	for(const auto& entry : totalsA)
	{
		EXPECT_EQ("2", entry.second) << entry.first << "\n" << ReadFile(archiveA);
	}

	EXPECT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroLifecycleOtherGroup", "-t", csvA}));
	EXPECT_EQ(otherIdentities, CsvIdentities(ReadCsv(csvA)));
	EXPECT_EQ(size_t{3}, ReadCsv(csvA).size());
	EXPECT_EQ(xmlAContents, ReadBinaryFile(xmlA));
	const auto reusedCsvContents = ReadBinaryFile(csvA);

	EXPECT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroLifecycleOtherGroup", "-j", xmlA}));
	const auto suitesA = ReadJUnitSuites(ReadFile(xmlA));
	ASSERT_EQ(size_t{1}, suitesA.size());
	EXPECT_EQ("CeleroLifecycleOtherGroup", suitesA[0].name);
	EXPECT_EQ(size_t{2}, suitesA[0].tests);
	EXPECT_EQ(otherNames, JUnitExperimentNames(ReadFile(xmlA)));
	EXPECT_EQ(reusedCsvContents, ReadBinaryFile(csvA));

	for(const auto& fileName : {csvA, xmlA, archiveA, csvB, xmlB, archiveB})
	{
		std::filesystem::remove(fileName);
	}
}

TEST(CeleroLifecycle, ArchiveIgnoresResultWithoutExperimentAfterLoadingHistory)
{
	const auto archive = LifecycleFileName("parentless-archive.csv");

	ASSERT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroLifecycleGroup", "-a", archive}));
	ASSERT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroLifecycleGroup", "-a", archive}));
	const auto contents = ReadBinaryFile(archive);
	ASSERT_EQ(size_t{2}, ArchiveTotalSamples(archive).size());

	celero::Experiment* parent{nullptr};
	EXPECT_NO_THROW(celero::Archive::Instance().add(std::make_shared<celero::ExperimentResult>(parent)));
	EXPECT_EQ(contents, ReadBinaryFile(archive));

	std::filesystem::remove(archive);
}

TEST(CeleroLifecycle, EarlyReturnsLeaveNoOutputSelected)
{
	const auto csv = LifecycleFileName("early.csv");
	const auto xml = LifecycleFileName("early.xml");
	const auto archive = LifecycleFileName("early-archive.csv");
	const auto missingDirectory = std::filesystem::current_path() / "celero-lifecycle-missing-directory";
	std::filesystem::remove_all(missingDirectory);
	const auto unreachableJson = (missingDirectory / "results.json").string();

	const std::vector<std::string> outputs{"-t", csv, "-j", xml, "-a", archive};
	auto withOutputs = [&outputs](std::vector<std::string> arguments)
	{
		arguments.insert(std::end(arguments), std::begin(outputs), std::end(outputs));
		return arguments;
	};

	EXPECT_EQ(celero::ExitCode::UsageError, RunCelero(withOutputs({"-g", "CeleroGroupThatIsNotRegistered"})));
	EXPECT_EQ(celero::ExitCode::Success, RunCelero(withOutputs({"--list"})));
	EXPECT_EQ(celero::ExitCode::UsageError, RunCelero(withOutputs({"-g", "CeleroLifecycleGroup", "--alpha", "1.5"})));
	EXPECT_EQ(celero::ExitCode::UsageError, RunCelero(withOutputs({"-g", "CeleroLifecycleGroup", "--json", unreachableJson})));

	RunLocalBenchmark("CeleroLifecycleEarlyReturnGraph");
	EXPECT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroLifecycleGroup"}));

	EXPECT_FALSE(std::filesystem::exists(csv));
	EXPECT_FALSE(std::filesystem::exists(xml));
	EXPECT_FALSE(std::filesystem::exists(archive));
	EXPECT_FALSE(std::filesystem::exists(missingDirectory));
}

TEST(CeleroLifecycle, PropagatedExceptionLeavesNoOutputSelected)
{
	const auto csv = LifecycleFileName("exception.csv");
	const auto xml = LifecycleFileName("exception.xml");
	const auto archive = LifecycleFileName("exception-archive.csv");
	const auto json = LifecycleFileName("exception.json");

	{
		const CatchExceptionsRestorer restorer;
		LifecycleExperimentThrows = true;
		EXPECT_THROW(RunCelero({"-g", "CeleroLifecycleProblemSpaceGroup", "-e", "0", "-t", csv, "-j", xml, "-a", archive}), std::runtime_error);
	}

	const auto rows = ReadCsv(csv);
	ASSERT_EQ(size_t{3}, rows.size());
	EXPECT_EQ((std::multiset<std::string>{"CeleroLifecycleProblemSpaceGroup.Reference", "CeleroLifecycleProblemSpaceGroup.Reference"}),
			  CsvIdentities(rows));
	EXPECT_EQ(size_t{2}, ReadJUnitTestcases(ReadFile(xml)).size());

	const auto csvContents = ReadBinaryFile(csv);
	const auto xmlContents = ReadBinaryFile(xml);
	const auto archiveContents = ReadBinaryFile(archive);

	RunLocalBenchmark("CeleroLifecycleExceptionGraph");
	EXPECT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroLifecycleGroup", "--json", json}));

	const auto document = ReadFile(json);
	EXPECT_NE(std::string::npos, document.find("\"exitCode\": 0"));
	EXPECT_EQ(size_t{2}, CountOccurrences(document, "\"isBaseline\": "));
	EXPECT_NE(std::string::npos, document.find("\"results\": 2"));

	testing::internal::CaptureStdout();
	const auto exitCode = RunCelero({"-g", "CeleroLifecycleGroup", "--json", "-"});
	const auto output = testing::internal::GetCapturedStdout();
	EXPECT_EQ(celero::ExitCode::Success, exitCode);
	ASSERT_FALSE(output.empty());
	EXPECT_EQ('{', output.front());
	EXPECT_EQ(size_t{2}, CountOccurrences(output, "\"isBaseline\": "));

	EXPECT_EQ(csvContents, ReadBinaryFile(csv));
	EXPECT_EQ(xmlContents, ReadBinaryFile(xml));
	EXPECT_EQ(archiveContents, ReadBinaryFile(archive));

	std::error_code error;
	EXPECT_TRUE(std::filesystem::remove(csv, error)) << error.message();
	std::filesystem::remove(xml);
	std::filesystem::remove(archive);
	std::filesystem::remove(json);
}

TEST(CeleroLifecycle, UserCallbacksReceiveEachResultOncePerRun)
{
	RegisterLifecycleCallbackOnce();
	const auto xml = LifecycleFileName("callbacks.xml");

	auto before = LifecycleCallbackCount;
	EXPECT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroLifecycleGroup", "-j", xml}));
	EXPECT_EQ(uint64_t{2}, LifecycleCallbackCount - before);

	before = LifecycleCallbackCount;
	EXPECT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroLifecycleGroup", "-j", xml}));
	EXPECT_EQ(uint64_t{2}, LifecycleCallbackCount - before);

	before = LifecycleCallbackCount;
	RunLocalBenchmark("CeleroLifecycleCallbackGraph");
	EXPECT_EQ(uint64_t{2}, LifecycleCallbackCount - before);

	before = LifecycleCallbackCount;
	EXPECT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroLifecycleProblemSpaceGroup"}));
	EXPECT_EQ(uint64_t{4}, LifecycleCallbackCount - before);

	before = LifecycleCallbackCount;
	EXPECT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroLifecycleProblemSpaceGroup"}));
	EXPECT_EQ(uint64_t{4}, LifecycleCallbackCount - before);

	std::filesystem::remove(xml);
}

TEST(Celero, RunWritesJUnitFailureForMissedBaselineTarget)
{
	const auto xml = LifecycleFileName("target-missed.xml");
	const auto json = LifecycleFileName("target-missed.json");

	EXPECT_EQ(celero::ExitCode::TargetMissed, RunCelero({"-g", "CeleroExitTargetGroup", "-j", xml, "--json", json}));

	const auto report = ReadFile(xml);
	const auto suites = ReadJUnitSuites(report);
	ASSERT_EQ(size_t{1}, suites.size());
	EXPECT_EQ("CeleroExitTargetGroup", suites[0].name);
	EXPECT_EQ(size_t{2}, suites[0].tests);
	EXPECT_EQ(size_t{1}, suites[0].failures);
	EXPECT_EQ(size_t{0}, suites[0].errors);

	const auto testcases = ReadJUnitTestcases(report);
	ASSERT_EQ(size_t{2}, testcases.size());

	for(const auto& testcase : testcases)
	{
		const auto name = ExperimentNameOf(testcase.first);
		EXPECT_EQ(std::string::npos, testcase.second.find("<error")) << name;

		if(name == "TwiceAsSlow")
		{
			EXPECT_NE(std::string::npos, testcase.second.find("<failure type=\"Performance objective not met.\"")) << testcase.second;
			EXPECT_NE(std::string::npos, testcase.second.find("exceeds objective baseline of 1.5")) << testcase.second;
		}
		else
		{
			EXPECT_EQ("Reference", name);
			EXPECT_EQ(std::string::npos, testcase.second.find("<failure")) << testcase.second;
		}
	}

	const auto document = ReadFile(json);
	EXPECT_NE(std::string::npos, document.find("\"targetsMissed\": 1"));
	EXPECT_NE(std::string::npos, document.find("\"exitCode\": 3"));

	std::filesystem::remove(xml);
	std::filesystem::remove(json);
}

TEST(Celero, RunWritesJUnitWithoutFailuresWhenBaselineTargetIsMet)
{
	const auto xml = LifecycleFileName("target-met.xml");

	EXPECT_EQ(celero::ExitCode::Success, RunCelero({"-g", "CeleroExitTargetMetGroup", "-j", xml}));

	const auto suites = ReadJUnitSuites(ReadFile(xml));
	ASSERT_EQ(size_t{1}, suites.size());
	EXPECT_EQ(size_t{2}, suites[0].tests);
	EXPECT_EQ(size_t{0}, suites[0].failures);
	EXPECT_EQ(size_t{0}, suites[0].errors);

	std::filesystem::remove(xml);
}

TEST(Celero, RunWritesJUnitErrorRatherThanTargetFailureForThrowingExperiment)
{
	const auto xml = LifecycleFileName("target-throws.xml");

	EXPECT_EQ(celero::ExitCode::ExecutionFailure, RunCelero({"-g", "CeleroLifecycleTargetThrowsGroup", "-j", xml}));

	const auto report = ReadFile(xml);
	const auto suites = ReadJUnitSuites(report);
	ASSERT_EQ(size_t{1}, suites.size());
	EXPECT_EQ(size_t{2}, suites[0].tests);
	EXPECT_EQ(size_t{0}, suites[0].failures);
	EXPECT_EQ(size_t{1}, suites[0].errors);

	for(const auto& testcase : ReadJUnitTestcases(report))
	{
		EXPECT_EQ(std::string::npos, testcase.second.find("<failure")) << testcase.second;

		if(ExperimentNameOf(testcase.first) == "Throws")
		{
			EXPECT_NE(std::string::npos, testcase.second.find("<error type=\"exception\"/>")) << testcase.second;
		}
	}

	std::filesystem::remove(xml);
}
