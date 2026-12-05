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
#include <vector>

namespace celero
{
	///
	/// \class ResultTable
	///
	/// \author	John Farrier
	///
	class ResultTable
	{
	public:
		///
		/// Singleton
		///
		static ResultTable& Instance();

		///
		/// Specify a file name for a results output file.
		///
		/// \param x	The name of the output file in which to store Celero's results.
		///
		void setFileName(const std::string& x);

		///
		/// Specify the ordered user-defined measurement columns of the results table.
		///
		/// Each row writes the value of every named field in this order and leaves a field empty when the result does not
		/// report it. When no fields have been specified, the columns are taken from the first result added to the file.
		/// The header is written once per file, so call this before the first result is added.
		///
		/// \param x	The user-defined measurement field names, as reported by UserDefinedMeasurementCollector::getFields().
		///
		void setUserDefinedFields(const std::vector<std::string>& x);

		///
		/// Force the output file (if any) to close
		///
		void closeFile();
		///
		/// Add a new result to the result table.
		///
		/// This should re-save on every new result so that the output can be monitored externally.
		///
		void add(std::shared_ptr<celero::ExperimentResult> x);

		///
		///
		///
		void save();

	private:
		///
		/// Default Constructor
		///
		ResultTable();

		///
		/// Default Destructor
		///
		~ResultTable();

		ResultTable(const ResultTable&) = delete;
		ResultTable& operator=(ResultTable const& other) = delete;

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

