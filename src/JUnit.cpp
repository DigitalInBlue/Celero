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

#include <assert.h>
#include <celero/Benchmark.h>
#include <celero/Comparison.h>
#include <celero/JUnit.h>
#include <celero/PimplImpl.h>
#include <celero/Timer.h>
#include <celero/Utilities.h>

#include <algorithm>
#include <fstream>
#include <iostream>
#include <map>
#include <vector>

using namespace celero;

namespace
{
	///
	/// The values of one ExperimentResult that the JUnit report needs, copied when the result is added.
	///
	struct ReportRecord
	{
		std::string experimentName;
		int64_t problemSpaceValue{0};
		uint64_t runTime{0};
		double baselineMeasurement{0.0};
		double baselineTarget{0.0};
		bool failure{false};
		bool targetMissed{false};
	};
} // namespace

///
/// \struct celero::JUnit::Impl
///
class celero::JUnit::Impl
{
public:
	std::string fileName;

	/// Report records grouped by benchmark group name.
	std::map<std::string, std::vector<ReportRecord>> records;
};

JUnit& JUnit::Instance()
{
	static JUnit singleton;
	return singleton;
}

void JUnit::setFileName(const std::string& x)
{
	assert(x.empty() == false);
	this->pimpl->fileName = x;
	this->pimpl->records.clear();
}

void JUnit::add(std::shared_ptr<celero::ExperimentResult> x)
{
	if(x == nullptr)
	{
		return;
	}

	const auto experiment = x->getExperiment();

	if(experiment == nullptr)
	{
		return;
	}

	ReportRecord record;
	record.experimentName = experiment->getName();
	record.problemSpaceValue = x->getProblemSpaceValue();
	record.failure = x->getFailure();
	record.runTime = record.failure ? 0 : x->getRunTime();
	record.targetMissed = celero::comparison::IsTargetMissed(*x);

	if(record.targetMissed == true)
	{
		record.baselineMeasurement = x->getBaselineMeasurement();
		record.baselineTarget = experiment->getBaselineTarget();
	}

	const auto benchmark = experiment->getBenchmark();
	const auto groupName = (benchmark != nullptr) ? benchmark->getName() : std::string();

	this->pimpl->records[groupName].push_back(record);
	this->save();
}

void JUnit::save()
{
	std::ofstream ofs;
	ofs.open(this->pimpl->fileName);

	if(ofs.is_open() == true)
	{
		const auto os = &ofs;

		*os << "<?xml version=\"1.0\" encoding=\"UTF-8\" ?>" << std::endl;

		for(const auto& suite : this->pimpl->records)
		{
			uint64_t testSuiteTime = 0;
			size_t testSuiteFailures = 0;
			size_t testSuiteErrors = 0;

			for(const auto& record : suite.second)
			{
				if(record.failure == true)
				{
					testSuiteErrors++;
					continue;
				}
				else if(record.targetMissed == true)
				{
					testSuiteFailures++;
				}

				testSuiteTime += record.runTime;
			}

			*os << "<testsuite errors=\"" << testSuiteErrors << "\" ";
			*os << "tests=\"" << suite.second.size() << "\" ";
			*os << "time=\"" << celero::timer::ConvertSystemTime(testSuiteTime) << "\" ";
			*os << "failures=\"" << testSuiteFailures << "\" ";
			*os << "name=\"" << suite.first << "\">" << std::endl;

			for(const auto& record : suite.second)
			{
				*os << "\t<testcase ";
				*os << "time=\"" << celero::timer::ConvertSystemTime(record.runTime) << "\" ";
				*os << "name=\"" << record.experimentName << "#" << record.problemSpaceValue << "\"";

				// Compare measured to objective
				if(record.failure == true)
				{
					// Error
					*os << ">" << std::endl;

					*os << "\t\t<error ";
					*os << "type=\"exception\"";
					*os << "/>" << std::endl;

					*os << "\t</testcase>" << std::endl;
				}
				else if(record.targetMissed == true)
				{
					// Failure
					*os << ">" << std::endl;

					*os << "\t\t<failure ";
					*os << "type=\"Performance objective not met.\" ";
					*os << "message=\"Measurement of " << record.baselineMeasurement << " exceeds objective baseline of " << record.baselineTarget
						<< "\" ";
					*os << "/>" << std::endl;

					*os << "\t</testcase>" << std::endl;
				}
				else
				{
					// Success
					*os << "/>" << std::endl;
				}
			}

			*os << "</testsuite>" << std::endl;
		}

		ofs.close();
	}
}
