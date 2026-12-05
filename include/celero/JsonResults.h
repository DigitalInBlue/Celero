#pragma once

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
#include <celero/Export.h>

#include <cstdint>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

namespace celero
{
	class ExperimentResult;

	///
	/// The version of the JSON results schema written by WriteJsonResults().
	///
	constexpr int JsonResultsSchemaVersion = 1;

	///
	/// \struct RunEnvironment
	///
	/// Facts about the process and host that produced a set of results.
	///
	struct RunEnvironment
	{
		std::string celeroVersion;
		std::string os;
		std::string architecture;
		std::string cpuModel;
		uint64_t logicalProcessors{0};
		double timerResolutionUs{0.0};
		std::string celeroBuildType;
		std::string benchmarkBuildType;
		std::string timestampUtc;
		std::string label;
	};

	///
	/// Captures the run environment of the current process.
	///
	/// \param benchmarkBuildType	"Release", "Debug", or "unknown", as determined in the benchmark executable.
	/// \param label				A caller-supplied label, such as a source revision.
	///
	CELERO_EXPORT RunEnvironment CaptureRunEnvironment(const std::string& benchmarkBuildType, const std::string& label);

	///
	/// Writes results as a JSON document conforming to schema version JsonResultsSchemaVersion.
	///
	/// Numbers are written in the classic locale regardless of the stream's locale; non-finite numbers are written as null.
	///
	/// \param os			The destination stream.
	/// \param results		The completed results, in completion order.
	/// \param comparisons	The baseline comparison of each result, at the same index.
	/// \param environment	The run environment.
	/// \param options		The comparison options used to compute comparisons.
	/// \param failOnSlower	Whether a slower verdict affects the exit status.
	/// \param exitCode		The exit status of the run.
	///
	/// \throws std::invalid_argument when results and comparisons differ in size.
	///
	CELERO_EXPORT void WriteJsonResults(std::ostream& os, const std::vector<std::shared_ptr<ExperimentResult>>& results,
										const std::vector<comparison::ComparisonResult>& comparisons, const RunEnvironment& environment,
										const comparison::ComparisonOptions& options, bool failOnSlower, int exitCode);
} // namespace celero
