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
#include <celero/Experiment.h>
#include <celero/ExperimentResult.h>
#include <celero/JsonResults.h>
#include <celero/Timer.h>
#include <celero/UserDefinedMeasurementCollector.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <utility>

#if defined(_M_X64) || defined(_M_IX86) || defined(__x86_64__) || defined(__i386__)
#define CELERO_JSON_HAS_CPUID
#if defined(_MSC_VER)
#include <intrin.h>
#else
#include <cpuid.h>
#endif
#endif

using namespace celero;

namespace
{
	class JsonWriter
	{
	public:
		explicit JsonWriter(std::ostream& x) : out(x)
		{
		}

		void beginObject()
		{
			this->beginValue();
			this->out << '{';
			this->scopes.push_back(Scope{});
		}

		void endObject()
		{
			this->endScope('}');
		}

		void beginArray(bool inlineValues)
		{
			this->beginValue();
			this->out << '[';

			Scope scope;
			scope.inlineValues = inlineValues;
			this->scopes.push_back(scope);
		}

		void endArray()
		{
			this->endScope(']');
		}

		void key(const std::string& x)
		{
			this->separator();
			this->writeString(x);
			this->out << ": ";
			this->pendingKey = true;
		}

		void string(const std::string& x)
		{
			this->beginValue();
			this->writeString(x);
		}

		void boolean(bool x)
		{
			this->beginValue();
			this->out << (x ? "true" : "false");
		}

		void integer(int64_t x)
		{
			this->beginValue();
			this->out << std::to_string(x);
		}

		void unsignedInteger(uint64_t x)
		{
			this->beginValue();
			this->out << std::to_string(x);
		}

		void number(double x)
		{
			this->beginValue();

			if(std::isfinite(x) == false)
			{
				this->out << "null";
				return;
			}

			std::ostringstream text;
			text.imbue(std::locale::classic());

			for(int precision = std::numeric_limits<double>::digits10; precision <= std::numeric_limits<double>::max_digits10; ++precision)
			{
				text.str(std::string());
				text << std::setprecision(precision) << x;

				std::istringstream parse(text.str());
				parse.imbue(std::locale::classic());

				auto roundTrip = 0.0;
				parse >> roundTrip;

				if(roundTrip == x)
				{
					break;
				}
			}

			this->out << text.str();
		}

		void null()
		{
			this->beginValue();
			this->out << "null";
		}

	private:
		struct Scope
		{
			bool first{true};
			bool inlineValues{false};
		};

		void separator()
		{
			if(this->scopes.empty() == true)
			{
				return;
			}

			auto& scope = this->scopes.back();

			if(scope.first == false)
			{
				this->out << (scope.inlineValues ? ", " : ",");
			}

			if(scope.inlineValues == false)
			{
				this->out << '\n' << std::string(this->scopes.size() * 2, ' ');
			}

			scope.first = false;
		}

		void beginValue()
		{
			if(this->pendingKey == true)
			{
				this->pendingKey = false;
			}
			else
			{
				this->separator();
			}
		}

		void endScope(char x)
		{
			const auto scope = this->scopes.back();
			this->scopes.pop_back();

			if(scope.first == false && scope.inlineValues == false)
			{
				this->out << '\n' << std::string(this->scopes.size() * 2, ' ');
			}

			this->out << x;
		}

		void writeString(const std::string& x)
		{
			this->out << '"';

			for(const auto c : x)
			{
				const auto code = static_cast<unsigned char>(c);

				if(c == '"')
				{
					this->out << "\\\"";
				}
				else if(c == '\\')
				{
					this->out << "\\\\";
				}
				else if(code < 0x20)
				{
					std::array<char, 8> escaped{};
					std::snprintf(escaped.data(), escaped.size(), "\\u%04x", static_cast<unsigned int>(code));
					this->out << escaped.data();
				}
				else
				{
					this->out << c;
				}
			}

			this->out << '"';
		}

		std::ostream& out;
		std::vector<Scope> scopes;
		bool pendingKey{false};
	};

	void NumberOrNull(JsonWriter& writer, const std::string& name, double x)
	{
		writer.key(name);
		writer.number(x);
	}

	std::string CpuModel()
	{
#ifdef CELERO_JSON_HAS_CPUID
		std::array<unsigned int, 12> brand{};

#if defined(_MSC_VER)
		std::array<int, 4> info{};
		__cpuid(info.data(), static_cast<int>(0x80000000));

		if(static_cast<unsigned int>(info[0]) < 0x80000004)
		{
			return "unknown";
		}

		for(unsigned int i = 0; i < 3; ++i)
		{
			__cpuid(info.data(), static_cast<int>(0x80000002 + i));
			std::memcpy(&brand[i * 4], info.data(), sizeof(int) * 4);
		}
#else
		unsigned int eax = 0;
		unsigned int ebx = 0;
		unsigned int ecx = 0;
		unsigned int edx = 0;

		if(__get_cpuid(0x80000000, &eax, &ebx, &ecx, &edx) == 0 || eax < 0x80000004)
		{
			return "unknown";
		}

		for(unsigned int i = 0; i < 3; ++i)
		{
			__get_cpuid(0x80000002 + i, &brand[i * 4], &brand[i * 4 + 1], &brand[i * 4 + 2], &brand[i * 4 + 3]);
		}
#endif

		std::string model(reinterpret_cast<const char*>(brand.data()), sizeof(unsigned int) * brand.size());
		model = model.c_str();

		const auto first = model.find_first_not_of(' ');

		if(first == std::string::npos)
		{
			return "unknown";
		}

		return model.substr(first, model.find_last_not_of(' ') - first + 1);
#else
		return "unknown";
#endif
	}

	std::string OperatingSystem()
	{
#if defined(_WIN32)
		return "windows";
#elif defined(__APPLE__)
		return "macos";
#elif defined(__linux__)
		return "linux";
#else
		return "unknown";
#endif
	}

	std::string Architecture()
	{
#if defined(_M_X64) || defined(__x86_64__)
		return "x86_64";
#elif defined(_M_IX86) || defined(__i386__)
		return "x86";
#elif defined(_M_ARM64) || defined(__aarch64__)
		return "arm64";
#elif defined(_M_ARM) || defined(__arm__)
		return "arm";
#else
		return "unknown";
#endif
	}

	std::string TimestampUtc()
	{
		const auto now = std::time(nullptr);
		std::tm utc{};

#ifdef _WIN32
		gmtime_s(&utc, &now);
#else
		gmtime_r(&now, &utc);
#endif

		std::array<char, 32> buffer{};
		std::strftime(buffer.data(), buffer.size(), "%Y-%m-%dT%H:%M:%SZ", &utc);
		return buffer.data();
	}

	void WriteResult(JsonWriter& writer, const ExperimentResult& x, const comparison::ComparisonResult& comparison)
	{
		const auto parent = x.getExperiment();
		const auto benchmark = (parent != nullptr) ? parent->getBenchmark() : nullptr;

		writer.beginObject();

		writer.key("group");
		writer.string(benchmark != nullptr ? benchmark->getName() : std::string());
		writer.key("experiment");
		writer.string(parent != nullptr ? parent->getName() : std::string());
		writer.key("isBaseline");
		writer.boolean(parent != nullptr && parent->getIsBaselineCase());
		writer.key("problemSpaceValue");
		writer.integer(x.getProblemSpaceValue());
		NumberOrNull(writer, "problemSpaceValueScale", x.getProblemSpaceValueScale());
		writer.key("samples");
		writer.unsignedInteger(parent != nullptr ? parent->getSamples() : 0);
		writer.key("iterations");
		writer.unsignedInteger(x.getProblemSpaceIterations());
		writer.key("threads");
		writer.unsignedInteger(parent != nullptr ? parent->getThreads() : 0);
		writer.key("complete");
		writer.boolean(x.getComplete());
		writer.key("failure");
		writer.boolean(x.getFailure());
		writer.key("timeUnit");
		writer.string("us");

		writer.key("sampleTotalsUs");
		writer.beginArray(true);

		for(const auto sample : x.getRunTimeSamples())
		{
			writer.integer(sample);
		}

		writer.endArray();

		const auto perIteration = comparison::PerIterationSamples(x);
		writer.key("perIterationUs");

		if(perIteration.empty() == true)
		{
			writer.null();
		}
		else
		{
			auto sum = 0.0;

			for(const auto value : perIteration)
			{
				sum += value;
			}

			const auto mean = sum / static_cast<double>(perIteration.size());
			auto squares = 0.0;

			for(const auto value : perIteration)
			{
				squares += (value - mean) * (value - mean);
			}

			const auto stddev = (perIteration.size() > 1) ? std::sqrt(squares / static_cast<double>(perIteration.size() - 1)) : 0.0;
			const auto p25 = comparison::Quantile(perIteration, 0.25);
			const auto p75 = comparison::Quantile(perIteration, 0.75);

			writer.beginObject();
			NumberOrNull(writer, "min", comparison::Quantile(perIteration, 0.0));
			NumberOrNull(writer, "p05", comparison::Quantile(perIteration, 0.05));
			NumberOrNull(writer, "p25", p25);
			NumberOrNull(writer, "median", comparison::Quantile(perIteration, 0.5));
			NumberOrNull(writer, "p75", p75);
			NumberOrNull(writer, "p95", comparison::Quantile(perIteration, 0.95));
			NumberOrNull(writer, "max", comparison::Quantile(perIteration, 1.0));
			NumberOrNull(writer, "mean", mean);
			NumberOrNull(writer, "stddev", stddev);
			NumberOrNull(writer, "iqr", p75 - p25);
			writer.endObject();
		}

		writer.key("ramBytes");

		if(x.getRAMStatistics().getSize() == 0)
		{
			writer.null();
		}
		else
		{
			writer.beginObject();
			writer.key("min");
			writer.integer(x.getRAMStatistics().getMin());
			NumberOrNull(writer, "mean", x.getRAMStatistics().getMean());
			writer.key("max");
			writer.integer(x.getRAMStatistics().getMax());
			writer.endObject();
		}

		writer.key("userDefined");
		writer.beginObject();

		const auto udmCollector = x.getUserDefinedMeasurements();

		if(udmCollector != nullptr)
		{
			auto aggregates = udmCollector->getAggregateValues();
			std::sort(std::begin(aggregates), std::end(aggregates));

			for(const auto& aggregate : aggregates)
			{
				NumberOrNull(writer, aggregate.first, aggregate.second);
			}
		}

		writer.endObject();

		const auto target = (parent != nullptr) ? parent->getBaselineTarget() : 0.0;
		const auto hasTarget = (parent != nullptr) && (parent->getIsBaselineCase() == false) && (target > 0.0);
		const auto ratioOfMinimums = (parent != nullptr && x.getFailure() == false) ? x.getBaselineMeasurement() : -1.0;

		writer.key("baseline");
		writer.beginObject();

		writer.key("target");
		if(hasTarget == true)
		{
			writer.number(target);
		}
		else
		{
			writer.null();
		}

		writer.key("ratioOfMinimums");
		if(ratioOfMinimums >= 0.0)
		{
			writer.number(ratioOfMinimums);
		}
		else
		{
			writer.null();
		}

		writer.key("targetMet");
		if(hasTarget == true && x.getFailure() == false && ratioOfMinimums >= 0.0)
		{
			writer.boolean(comparison::IsTargetMissed(x) == false);
		}
		else
		{
			writer.null();
		}

		NumberOrNull(writer, "ratioOfMedians", comparison.ratioOfMedians);
		NumberOrNull(writer, "ciLow", comparison.ciLow);
		NumberOrNull(writer, "ciHigh", comparison.ciHigh);
		NumberOrNull(writer, "pValue", comparison.pValue);
		writer.key("verdict");
		writer.string(comparison::ToString(comparison.verdict));

		writer.endObject();
		writer.endObject();
	}
} // namespace

RunEnvironment celero::CaptureRunEnvironment(const std::string& benchmarkBuildType, const std::string& label)
{
	RunEnvironment environment;

#ifdef CELERO_VERSION_STRING
	environment.celeroVersion = CELERO_VERSION_STRING;
#else
	environment.celeroVersion = "unknown";
#endif

	environment.os = OperatingSystem();
	environment.architecture = Architecture();
	environment.cpuModel = CpuModel();
	environment.logicalProcessors = std::thread::hardware_concurrency();
	environment.timerResolutionUs = celero::timer::CachePerformanceFrequency(true);

#ifdef NDEBUG
	environment.celeroBuildType = "Release";
#else
	environment.celeroBuildType = "Debug";
#endif

	environment.benchmarkBuildType = benchmarkBuildType;
	environment.timestampUtc = TimestampUtc();
	environment.label = label;

	return environment;
}

void celero::WriteJsonResults(std::ostream& os, const std::vector<std::shared_ptr<ExperimentResult>>& results,
							  const std::vector<comparison::ComparisonResult>& comparisons, const RunEnvironment& environment,
							  const comparison::ComparisonOptions& options, bool failOnSlower, int exitCode)
{
	if(results.size() != comparisons.size())
	{
		throw std::invalid_argument("WriteJsonResults requires one comparison per result.");
	}

	std::ostringstream document;
	document.imbue(std::locale::classic());

	JsonWriter writer(document);

	writer.beginObject();

	writer.key("schemaVersion");
	writer.integer(JsonResultsSchemaVersion);
	writer.key("celeroVersion");
	writer.string(environment.celeroVersion);
	writer.key("exitCode");
	writer.integer(exitCode);

	writer.key("environment");
	writer.beginObject();
	writer.key("os");
	writer.string(environment.os);
	writer.key("architecture");
	writer.string(environment.architecture);
	writer.key("cpuModel");
	writer.string(environment.cpuModel);
	writer.key("logicalProcessors");
	writer.unsignedInteger(environment.logicalProcessors);
	NumberOrNull(writer, "timerResolutionUs", environment.timerResolutionUs);
	writer.key("celeroBuildType");
	writer.string(environment.celeroBuildType);
	writer.key("benchmarkBuildType");
	writer.string(environment.benchmarkBuildType);
	writer.key("timestampUtc");
	writer.string(environment.timestampUtc);
	writer.key("label");
	writer.string(environment.label);
	writer.endObject();

	writer.key("options");
	writer.beginObject();
	NumberOrNull(writer, "alpha", options.alpha);
	NumberOrNull(writer, "confidence", options.confidence);
	writer.key("bootstrapResamples");
	writer.unsignedInteger(options.resamples);
	writer.key("seed");
	writer.unsignedInteger(options.seed);
	writer.key("failOnSlower");
	writer.boolean(failOnSlower);
	writer.endObject();

	uint64_t failures = 0;
	uint64_t targetsMissed = 0;
	uint64_t faster = 0;
	uint64_t slower = 0;
	uint64_t indistinguishable = 0;
	uint64_t otherVerdicts = 0;

	writer.key("results");
	writer.beginArray(false);

	for(size_t i = 0; i < results.size(); ++i)
	{
		const auto& result = *results[i];
		WriteResult(writer, result, comparisons[i]);

		if(result.getFailure() == true)
		{
			++failures;
		}

		if(comparison::IsTargetMissed(result) == true)
		{
			++targetsMissed;
		}

		switch(comparisons[i].verdict)
		{
			case comparison::Verdict::Faster:
				++faster;
				break;
			case comparison::Verdict::Slower:
				++slower;
				break;
			case comparison::Verdict::Indistinguishable:
				++indistinguishable;
				break;
			case comparison::Verdict::Baseline:
				break;
			default:
				++otherVerdicts;
				break;
		}
	}

	writer.endArray();

	writer.key("summary");
	writer.beginObject();
	writer.key("results");
	writer.unsignedInteger(results.size());
	writer.key("failures");
	writer.unsignedInteger(failures);
	writer.key("targetsMissed");
	writer.unsignedInteger(targetsMissed);
	writer.key("faster");
	writer.unsignedInteger(faster);
	writer.key("slower");
	writer.unsignedInteger(slower);
	writer.key("indistinguishable");
	writer.unsignedInteger(indistinguishable);
	writer.key("otherVerdicts");
	writer.unsignedInteger(otherVerdicts);
	writer.endObject();

	writer.endObject();

	os << document.str() << '\n';
}
