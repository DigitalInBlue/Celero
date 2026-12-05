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
#include <celero/JsonResults.h>
#include <gtest/gtest.h>

#include <locale>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
	struct SingleResult
	{
		explicit SingleResult(const std::string& groupName)
			: benchmark(std::make_shared<celero::Benchmark>(groupName)), experiment(std::make_shared<celero::Experiment>(benchmark))
		{
			this->experiment->setName("Experiment");
			this->experiment->addProblemSpace(std::make_shared<celero::TestFixture::ExperimentValue>(0, 10));
			this->result = this->experiment->getResult(0);
			this->result->addRunTimeSample(100);
			this->result->addRunTimeSample(120);
		}

		std::shared_ptr<celero::Benchmark> benchmark;
		std::shared_ptr<celero::Experiment> experiment;
		std::shared_ptr<celero::ExperimentResult> result;
	};

	std::string Write(const SingleResult& x, std::ostringstream& stream, int exitCode = 0)
	{
		celero::RunEnvironment environment;
		environment.label = "label";

		celero::WriteJsonResults(stream, {x.result}, {celero::comparison::ComparisonResult{}}, environment, celero::comparison::ComparisonOptions{},
								 false, exitCode);

		return stream.str();
	}

	std::string Write(const SingleResult& x, int exitCode = 0)
	{
		std::ostringstream stream;
		return Write(x, stream, exitCode);
	}

	std::locale DecimalCommaLocale()
	{
		for(const auto name : {"de-DE", "de_DE.UTF-8", "de_DE.utf8", "de_DE", "German"})
		{
			try
			{
				return std::locale(name);
			}
			catch(const std::runtime_error&)
			{
			}
		}

		return std::locale::classic();
	}
} // namespace

TEST(JsonResults, WritesSchemaVersionExitCodeAndResultFields)
{
	const SingleResult x("JsonGroup");
	const auto json = Write(x, 3);

	EXPECT_NE(std::string::npos, json.find("\"schemaVersion\": 1"));
	EXPECT_NE(std::string::npos, json.find("\"exitCode\": 3"));
	EXPECT_NE(std::string::npos, json.find("\"group\": \"JsonGroup\""));
	EXPECT_NE(std::string::npos, json.find("\"experiment\": \"Experiment\""));
	EXPECT_NE(std::string::npos, json.find("\"sampleTotalsUs\": [100, 120]"));
	EXPECT_NE(std::string::npos, json.find("\"median\": 11"));
	EXPECT_NE(std::string::npos, json.find("\"label\": \"label\""));
	EXPECT_NE(std::string::npos, json.find("\"alpha\": 0.05"));
	EXPECT_NE(std::string::npos, json.find("\"userDefined\": {}"));
	EXPECT_EQ('{', json.front());
	EXPECT_EQ("}\n", json.substr(json.size() - 2));
}

TEST(JsonResults, EscapesQuotesBackslashesAndControlCharacters)
{
	const SingleResult x("Group\"\\\n");
	const auto json = Write(x);

	EXPECT_NE(std::string::npos, json.find(R"("group": "Group\"\\\u000a")"));
}

TEST(JsonResults, WritesNonFiniteNumbersAsNull)
{
	const SingleResult x("JsonNullGroup");
	const auto json = Write(x);

	EXPECT_NE(std::string::npos, json.find("\"pValue\": null"));
	EXPECT_NE(std::string::npos, json.find("\"ratioOfMedians\": null"));
	EXPECT_NE(std::string::npos, json.find("\"verdict\": \"no-baseline\""));
}

TEST(JsonResults, WritesClassicLocaleNumbersOnStreamWithDecimalComma)
{
	const auto locale = DecimalCommaLocale();

	if(std::use_facet<std::numpunct<char>>(locale).decimal_point() != ',')
	{
		GTEST_SKIP() << "No locale with a decimal comma is installed.";
	}

	const SingleResult x("JsonLocaleGroup");

	std::ostringstream stream;
	stream.imbue(locale);
	const auto json = Write(x, stream);

	EXPECT_NE(std::string::npos, json.find("\"alpha\": 0.05"));
	EXPECT_NE(std::string::npos, json.find("\"median\": 11"));
}

TEST(JsonResults, RejectsMismatchedComparisons)
{
	const SingleResult x("JsonMismatchGroup");
	std::ostringstream stream;

	EXPECT_THROW(celero::WriteJsonResults(stream, {x.result}, {}, celero::RunEnvironment{}, celero::comparison::ComparisonOptions{}, false, 0),
				 std::invalid_argument);
}

TEST(JsonResults, CaptureRunEnvironmentRecordsVersionTimestampAndCallerValues)
{
	const auto environment = celero::CaptureRunEnvironment("Release", "rev-1");

	EXPECT_FALSE(environment.celeroVersion.empty());
	EXPECT_NE("unknown", environment.celeroVersion);
	EXPECT_FALSE(environment.os.empty());
	EXPECT_EQ("Release", environment.benchmarkBuildType);
	EXPECT_EQ("rev-1", environment.label);
	ASSERT_EQ(size_t{20}, environment.timestampUtc.size());
	EXPECT_EQ('Z', environment.timestampUtc.back());
	EXPECT_GT(environment.timerResolutionUs, 0.0);
}
