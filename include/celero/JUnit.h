#pragma once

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

#include <celero/Experiment.h>
#include <celero/Pimpl.h>

#include <string>

namespace celero
{
	///
	/// \class JUnit
	///
	/// \author	John Farrier
	///
	class JUnit
	{
	public:
		///
		/// Singleton
		///
		static JUnit& Instance();

		///
		/// Specify a file name for a results output file and start a fresh report.
		///
		/// Every record added before this call is discarded, including when x names the file already selected.
		///
		/// \param x	The name of the output file in which to store Celero's results. Must not be empty.
		///
		void setFileName(const std::string& x);

		///
		/// Add a new result to the JUnit output XML.
		///
		/// Copies the values the report needs (experiment name, problem space value, run time, failure, and target
		/// outcome) from x, its owning Experiment, and that Experiment's Benchmark, then re-saves the file so that the
		/// output can be monitored externally. x->getExperiment() is a borrowed pointer and must refer to a live
		/// Experiment during this call; the report does not retain x or its parent. A null result or a result without
		/// a parent is ignored. Distinct calls produce distinct testcases.
		///
		void add(std::shared_ptr<celero::ExperimentResult> x);

		///
		/// Save the JUnit (XUnit) formatted file to the given file name from the copied report records.
		///
		void save();

	private:
		///
		/// \brief	Pimpl Idiom
		///
		class Impl;

		///
		/// \brief	Pimpl Idiom
		///
		Pimpl<Impl> pimpl;
	};
} // namespace celero

