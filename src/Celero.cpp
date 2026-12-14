///
/// \author	John Farrier
///
/// \copyright Copyright 2015-2023 John Farrier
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
#include <celero/CommandLine.h>
#include <celero/Comparison.h>
#include <celero/Console.h>
#include <celero/Distribution.h>
#include <celero/Exceptions.h>
#include <celero/Executor.h>
#include <celero/JUnit.h>
#include <celero/JsonResults.h>
#include <celero/Print.h>
#include <celero/ResultTable.h>
#include <celero/TestVector.h>
#include <celero/UserDefinedMeasurement.h>
#include <celero/Utilities.h>

#include <cassert>
#include <cmath>
#include <fstream>
#include <iostream>
#include <memory>
#include <set>
#include <vector>

using namespace celero;

namespace
{
	///
	/// Results, outcome counters and built-in output sinks for one call to celero::Run().
	///
	/// Result callbacks registered with AddExperimentResultCompleteFunction() persist for the life of the process, so
	/// this state is process-wide and its single dispatching callback is registered once, on first use. The callback
	/// does nothing unless a run is active: results that the executor produces outside celero::Run() reach user
	/// callbacks only. Each sink receives results only while the run that selected it is active.
	///
	class RunStatus
	{
	public:
		static RunStatus& Instance()
		{
			static RunStatus singleton;
			return singleton;
		}

		void begin()
		{
			this->active = false;
			this->resultTableEnabled = false;
			this->archiveEnabled = false;
			this->junitEnabled = false;
			this->results.clear();
			this->comparisons.clear();
			this->failures = 0;
			this->targetsMissed = 0;
			this->missingBaselines = 0;
		}

		void end()
		{
			this->active = false;
			this->archiveEnabled = false;
			this->junitEnabled = false;

			if(this->resultTableEnabled == true)
			{
				this->resultTableEnabled = false;
				celero::ResultTable::Instance().closeFile();
			}

			this->results.clear();
			this->comparisons.clear();
		}

		void activate()
		{
			this->active = true;
		}

		void enableResultTable()
		{
			this->resultTableEnabled = true;
		}

		void enableArchive()
		{
			this->archiveEnabled = true;
		}

		void enableJUnit()
		{
			this->junitEnabled = true;
		}

		void dispatch(const std::shared_ptr<celero::ExperimentResult>& x)
		{
			if((this->active == false) || (x == nullptr))
			{
				return;
			}

			this->add(x);

			if(this->resultTableEnabled == true)
			{
				celero::ResultTable::Instance().add(x);
			}

			if(this->archiveEnabled == true)
			{
				celero::Archive::Instance().add(x);
			}

			if(this->junitEnabled == true)
			{
				celero::JUnit::Instance().add(x);
			}
		}

		void addMissingBaseline()
		{
			++this->missingBaselines;
		}

		void compare(const celero::comparison::ComparisonOptions& options)
		{
			this->comparisons.clear();
			this->comparisons.reserve(this->results.size());

			for(const auto& result : this->results)
			{
				this->comparisons.push_back(celero::comparison::Compare(*result, options));
			}
		}

		int exitCode(bool failOnSlower) const
		{
			if((this->failures > 0) || (this->missingBaselines > 0))
			{
				return celero::ExitCode::ExecutionFailure;
			}

			if(this->targetsMissed > 0)
			{
				return celero::ExitCode::TargetMissed;
			}

			if(failOnSlower == true)
			{
				for(const auto& comparison : this->comparisons)
				{
					if(comparison.verdict == celero::comparison::Verdict::Slower)
					{
						return celero::ExitCode::SlowerThanBaseline;
					}
				}
			}

			return celero::ExitCode::Success;
		}

		const std::vector<std::shared_ptr<celero::ExperimentResult>>& getResults() const
		{
			return this->results;
		}

		const std::vector<celero::comparison::ComparisonResult>& getComparisons() const
		{
			return this->comparisons;
		}

	private:
		RunStatus()
		{
			celero::AddExperimentResultCompleteFunction([](std::shared_ptr<celero::ExperimentResult> x) { RunStatus::Instance().dispatch(x); });
		}

		void add(const std::shared_ptr<celero::ExperimentResult>& x)
		{
			this->results.push_back(x);

			if(x->getFailure() == true)
			{
				++this->failures;
			}
			else if(celero::comparison::IsTargetMissed(*x) == true)
			{
				++this->targetsMissed;
			}
		}

		std::vector<std::shared_ptr<celero::ExperimentResult>> results;
		std::vector<celero::comparison::ComparisonResult> comparisons;
		uint64_t failures{0};
		uint64_t targetsMissed{0};
		uint64_t missingBaselines{0};
		bool active{false};
		bool resultTableEnabled{false};
		bool archiveEnabled{false};
		bool junitEnabled{false};
	};

	///
	/// Bounds RunStatus to one call to celero::Run().
	///
	/// Construction resets the counters and disables every sink. Destruction, on every return path and during exception
	/// propagation, deactivates the run, disables every sink, closes a result table this run selected, and releases the
	/// retained results. A function's return value is initialized before its locals are destroyed, so the release
	/// follows the final comparison, JSON output and exit status.
	///
	class ActiveRun
	{
	public:
		ActiveRun()
		{
			RunStatus::Instance().begin();
		}

		~ActiveRun()
		{
			RunStatus::Instance().end();
		}

		ActiveRun(const ActiveRun&) = delete;
		ActiveRun& operator=(const ActiveRun&) = delete;
	};

	///
	/// Sends std::cout to the std::cerr buffer while engaged and restores it on destruction.
	///
	class StandardOutputRedirect
	{
	public:
		StandardOutputRedirect() = default;
		StandardOutputRedirect(const StandardOutputRedirect&) = delete;
		StandardOutputRedirect& operator=(const StandardOutputRedirect&) = delete;

		~StandardOutputRedirect()
		{
			if(this->saved != nullptr)
			{
				try
				{
					std::cout.flush();
				}
				catch(...)
				{
				}

				try
				{
					std::cout.rdbuf(this->saved);
				}
				catch(...)
				{
				}
			}
		}

		///
		/// \returns The original std::cout buffer.
		///
		std::streambuf* engage()
		{
			this->saved = std::cout.rdbuf(std::cerr.rdbuf());
			return this->saved;
		}

	private:
		std::streambuf* saved{nullptr};
	};
} // namespace

std::shared_ptr<celero::Benchmark> celero::RegisterTest(const char* groupName, const char* benchmarkName, const uint64_t samples,
														const uint64_t iterations, const uint64_t threads,
														std::shared_ptr<celero::Factory> experimentFactory, const double target)
{
	if(groupName != nullptr && benchmarkName != nullptr)
	{
		auto bm = celero::TestVector::Instance()[groupName];

		if(bm == nullptr)
		{
			bm = std::make_shared<Benchmark>(groupName);
			celero::TestVector::Instance().push_back(bm);
		}

		auto p = std::make_shared<Experiment>(bm);
		p->setIsBaselineCase(false);
		p->setName(benchmarkName);
		p->setSamples(samples);
		p->setIterations(iterations);
		p->setThreads(threads);
		p->setFactory(experimentFactory);
		p->setBaselineTarget(target);

		bm->addExperiment(p);

		return bm;
	}

	return nullptr;
}

std::shared_ptr<celero::Benchmark> celero::RegisterBaseline(const char* groupName, const char* benchmarkName, const uint64_t samples,
															const uint64_t iterations, const uint64_t threads,
															std::shared_ptr<celero::Factory> experimentFactory)
{
	if(groupName != nullptr && benchmarkName != nullptr)
	{
		auto bm = celero::TestVector::Instance()[groupName];

		if(bm == nullptr)
		{
			bm = std::make_shared<Benchmark>(groupName);
			celero::TestVector::Instance().push_back(bm);
		}

		auto p = std::make_shared<Experiment>(bm);
		p->setIsBaselineCase(true);
		p->setName(benchmarkName);
		p->setSamples(samples);
		p->setIterations(iterations);
		p->setThreads(threads);
		p->setFactory(experimentFactory);
		p->setBaselineTarget(1.0);

		bm->setBaseline(p);

		return bm;
	}

	return nullptr;
}

int celero::Run(int argc, char** argv)
{
	return celero::Run(argc, argv, "unknown");
}

int celero::Run(int argc, char** argv, const char* benchmarkBuildType)
{
	cmdline::parser args;
	args.add("list", 'l', "Prints a list of all available benchmarks.");
	args.add<std::string>("group", 'g', "Runs a specific group of benchmarks.", false, "");
	args.add<std::string>("outputTable", 't', "Saves a results table to the named file.", false, "");
	args.add<std::string>("junit", 'j', "Saves a JUnit XML-formatted file to the named file.", false, "");
	args.add<std::string>("archive", 'a', "Saves or updates a result archive file.", false, "");
	args.add<uint64_t>("distribution", 'd', "Builds a file to help characterize the distribution of measurements and exits.", false, 0);
	args.add<bool>("catchExceptions", 'e', "Allows Celero to catch exceptions and continue processing following benchmarks.", false, true);
	args.add<double>("alpha", 0, "Significance level, in [0, 1], for faster and slower verdicts against the baseline.", false, 0.05);
	args.add<uint64_t>("seed", 0, "Seed for the bootstrap confidence intervals of baseline comparisons.", false, 0);
	args.add("failOnSlower", 0, "Returns exit status 4 when any experiment is statistically slower than its baseline.");
	args.add<std::string>("json", 0, "Writes machine-readable results to the named file, or to standard output when the name is -.", false, "");
	args.add<std::string>("label", 0, "A caller-supplied label, such as a source revision, recorded in JSON results.", false, "");
	args.parse_check(argc, argv);

	const ActiveRun activeRun;

	celero::comparison::ComparisonOptions comparisonOptions;
	comparisonOptions.alpha = args.get<double>("alpha");
	comparisonOptions.seed = args.get<uint64_t>("seed");
	const auto failOnSlower = args.exist("failOnSlower");

	if(!(comparisonOptions.alpha >= 0.0 && comparisonOptions.alpha <= 1.0))
	{
		std::cerr << "Error. --alpha must be in [0, 1].\n";
		return celero::ExitCode::UsageError;
	}

	if(args.exist("list") == true)
	{
		auto& tests = celero::TestVector::Instance();
		std::vector<std::string> testNames;

		for(auto i = size_t(0); i < tests.size(); i++)
		{
			auto bm = celero::TestVector::Instance()[i];

			if(bm != nullptr)
			{
				testNames.push_back(bm->getName());
			}
		}

		std::sort(std::begin(testNames), std::end(testNames));

		std::cout << "Available tests:" << std::endl;
		for(auto i : testNames)
		{
			std::cout << "\t" << i << std::endl;
		}

		return celero::ExitCode::Success;
	}

	const auto jsonTarget = args.get<std::string>("json");
	StandardOutputRedirect standardOutputRedirect;
	std::ofstream jsonFile;
	std::streambuf* jsonBuffer = nullptr;

	if(jsonTarget == "-")
	{
		jsonBuffer = standardOutputRedirect.engage();
	}
	else if(jsonTarget.empty() == false)
	{
		jsonFile.open(jsonTarget);

		if(jsonFile.is_open() == false)
		{
			std::cerr << "Error. Unable to open \"" << jsonTarget << "\" for JSON results.\n";
			return celero::ExitCode::UsageError;
		}

		jsonBuffer = jsonFile.rdbuf();
	}

	auto finish = [&](int exitCode)
	{
		if(jsonBuffer != nullptr)
		{
			const auto environment =
				celero::CaptureRunEnvironment(benchmarkBuildType != nullptr ? benchmarkBuildType : "unknown", args.get<std::string>("label"));

			std::ostream jsonStream(jsonBuffer);
			celero::WriteJsonResults(jsonStream, RunStatus::Instance().getResults(), RunStatus::Instance().getComparisons(), environment,
									 comparisonOptions, failOnSlower, exitCode);
			jsonStream.flush();
		}

		return exitCode;
	};

#ifdef _DEBUG
	std::cout << "Celero is running in Debug.  Results are for debugging only as any measurements made while in Debug are likely not representative "
				 "of non-debug results."
			  << std::endl
			  << std::endl;
#endif

	// Initial output
	std::cout << "Celero" << std::endl;

	// Disable dynamic CPU frequency scaling
	celero::timer::CachePerformanceFrequency(false);

	// Shall we build a distribution?
	auto intArgument = args.get<uint64_t>("distribution");
	if(intArgument > 0)
	{
		RunDistribution(intArgument);
	}

	const auto groupName = args.get<std::string>("group");

	if((groupName.empty() == false) && (celero::TestVector::Instance().containsGroup(groupName) == false))
	{
		std::cerr << "Error. The specified group \"" << groupName << "\" does not exist.\n";
		return finish(celero::ExitCode::UsageError);
	}

	// Has a result output file been specified?
	auto argument = args.get<std::string>("outputTable");
	if(argument.empty() == false)
	{
		std::cout << "Writing results to: " << argument << std::endl;
		RunStatus::Instance().enableResultTable();
		celero::ResultTable::Instance().setFileName(argument);
	}

	// Has a result output file been specified?
	argument = args.get<std::string>("archive");
	if(argument.empty() == false)
	{
		std::cout << "Archiving results to: " << argument << std::endl;
		celero::Archive::Instance().setFileName(argument);
		RunStatus::Instance().enableArchive();
	}

	// Has a JUnit output file been specified?
	argument = args.get<std::string>("junit");
	if(argument.empty() == false)
	{
		std::cout << "Writing JUnit results to: " << argument << std::endl;
		celero::JUnit::Instance().setFileName(argument);
		RunStatus::Instance().enableJUnit();
	}

	// Has a flag to catch exceptions or not been specified?
	if(args.exist("catchExceptions") == true)
	{
		ExceptionSettings::SetCatchExceptions(args.get<bool>("catchExceptions"));
	}

	// Collect all user-defined fields
	std::set<std::string> userDefinedFields;
	auto collectFromExperiment = [&](std::shared_ptr<Experiment> e)
	{
		if(e == nullptr)
		{
			return;
		}

		e->resetResults();

		if(e->getFactory() == nullptr)
		{
			return;
		}

		auto test = e->getFactory()->Create();
		UserDefinedMeasurementCollector udmCollector(test);
		for(const auto& fieldName : udmCollector.getFields(test))
		{
			userDefinedFields.insert(fieldName);
		}
	};

	auto prepareBenchmark = [&](std::shared_ptr<Benchmark> bmark)
	{
		if(bmark->getBaseline() == nullptr)
		{
			RunStatus::Instance().addMissingBaseline();
		}

		collectFromExperiment(bmark->getBaseline());

		const auto experimentSize = bmark->getExperimentSize();

		for(size_t i = 0; i < experimentSize; i++)
		{
			collectFromExperiment(bmark->getExperiment(i));
		}

		return bmark->getName().length();
	};

	// PrintConstants::ColumnWidth
	auto maxGroupNameLength = size_t(15);

	if(groupName.empty() == false)
	{
		auto bmark = celero::TestVector::Instance()[groupName];

		if(bmark != nullptr)
		{
			const auto groupNameLength = prepareBenchmark(bmark);
			maxGroupNameLength = std::max(maxGroupNameLength, groupNameLength);
		}
	}
	else
	{
		for(size_t i = 0; i < celero::TestVector::Instance().size(); i++)
		{
			auto bmark = celero::TestVector::Instance()[i];

			if(bmark != nullptr)
			{
				const auto groupNameLength = prepareBenchmark(bmark);
				maxGroupNameLength = std::max(maxGroupNameLength, groupNameLength);
			}
		}
	}

	std::vector<std::string> userDefinedFieldsOrder(userDefinedFields.begin(), userDefinedFields.end());

	celero::ResultTable::Instance().setUserDefinedFields(userDefinedFieldsOrder);

	Printer::get().initialize(userDefinedFieldsOrder);
	Printer::get().TableBanner(maxGroupNameLength);

	RunStatus::Instance().activate();

	const auto startTime = celero::timer::GetSystemTime();

	if(groupName.empty() == false)
	{
		executor::Run(groupName);
	}
	else
	{
		executor::RunAll();
	}

	const auto totalTime = celero::timer::ConvertSystemTime(celero::timer::GetSystemTime() - startTime);

	// Final output.
	auto hours = std::to_string(static_cast<int>(totalTime) / SecondsPerHour);
	auto minutes = std::to_string((static_cast<int>(totalTime) % SecondsPerHour) / SecondsPerMinute);
	auto seconds = std::to_string(fmod(totalTime, static_cast<double>(SecondsPerMinute)));

	if(hours.length() < 2)
	{
		hours = std::string("0") + hours;
	}

	if(minutes.length() < 2)
	{
		minutes = std::string("0") + minutes;
	}

	if(fmod(totalTime, 60.0) < 10.0)
	{
		seconds = std::string("0") + seconds;
	}

	std::cout << "Completed in " << hours << ":" << minutes << ":" << seconds << std::endl;

	if(failOnSlower == true || jsonBuffer != nullptr)
	{
		RunStatus::Instance().compare(comparisonOptions);
	}

	return finish(RunStatus::Instance().exitCode(failOnSlower));
}
