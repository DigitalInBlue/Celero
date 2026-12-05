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

#include <celero/Export.h>

#include <vector>

namespace celero
{
	class ExperimentResult;

	namespace comparison
	{
		///
		/// Computes a quantile by linear interpolation between order statistics (Hyndman-Fan type 7).
		///
		/// \param values	The sample. It does not need to be sorted.
		/// \param q		The probability, in [0, 1].
		///
		/// \throws std::invalid_argument when values is empty or q is outside [0, 1].
		///
		CELERO_EXPORT double Quantile(std::vector<double> values, double q);

		///
		/// Converts a result's run time samples to microseconds per iteration.
		///
		/// \returns One value per recorded sample, or an empty vector when the result has no iterations.
		///
		CELERO_EXPORT std::vector<double> PerIterationSamples(const ExperimentResult& x);
	} // namespace comparison
} // namespace celero
