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

#include <cstddef>
#include <cstdint>
#include <limits>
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

		///
		/// \returns true when the result did not fail, its experiment declares a baseline target, and the ratio of minimums
		/// to the baseline exceeds that target. This is the rule the JUnit output applies.
		///
		CELERO_EXPORT bool IsTargetMissed(const ExperimentResult& x);

		///
		/// Computes the two-sided Mann-Whitney U test p-value for a difference in location between two samples.
		///
		/// Uses the normal approximation with continuity and tie corrections. Returns 1.0 when the tie-corrected variance is
		/// zero, which occurs when every value in both samples is equal.
		///
		/// \throws std::invalid_argument when either sample is empty.
		///
		CELERO_EXPORT double MannWhitneyPValue(const std::vector<double>& a, const std::vector<double>& b);

		///
		/// \struct ConfidenceInterval
		///
		struct ConfidenceInterval
		{
			double low{std::numeric_limits<double>::quiet_NaN()};
			double high{std::numeric_limits<double>::quiet_NaN()};
		};

		///
		/// Computes a percentile bootstrap confidence interval on median(experiment) / median(baseline).
		///
		/// Each resample draws indices from std::mt19937_64 reduced modulo the sample size, so a given seed yields the same
		/// interval on every platform. A resample whose baseline median is zero contributes positive infinity.
		///
		/// \param experiment	The experiment sample.
		/// \param baseline		The baseline sample.
		/// \param resamples	The number of bootstrap resamples. Must be at least 1.
		/// \param confidence	The two-sided confidence level, in (0, 1).
		/// \param seed			The random engine seed.
		///
		/// \throws std::invalid_argument when either sample is empty, resamples is 0, or confidence is outside (0, 1).
		///
		CELERO_EXPORT ConfidenceInterval BootstrapRatioOfMedians(const std::vector<double>& experiment, const std::vector<double>& baseline,
																 uint64_t resamples, double confidence, uint64_t seed);

		///
		/// \enum Verdict
		///
		/// The outcome of comparing an experiment result with its baseline result.
		///
		enum class Verdict
		{
			Baseline,
			Failed,
			NoBaseline,
			InsufficientSamples,
			Unmeasurable,
			Faster,
			Slower,
			Indistinguishable
		};

		///
		/// \returns The lowercase, hyphenated name of the verdict, such as "insufficient-samples".
		///
		CELERO_EXPORT const char* ToString(Verdict x);

		///
		/// The minimum number of samples each side of a comparison needs before a statistical verdict is given.
		///
		constexpr std::size_t MinimumSamples = 5;

		///
		/// \struct ComparisonOptions
		///
		struct ComparisonOptions
		{
			double alpha{0.05};
			double confidence{0.95};
			uint64_t resamples{2000};
			uint64_t seed{0};
		};

		///
		/// \struct ComparisonResult
		///
		/// Statistics are NaN unless the verdict is Faster, Slower, or Indistinguishable.
		///
		struct ComparisonResult
		{
			Verdict verdict{Verdict::NoBaseline};
			double ratioOfMedians{std::numeric_limits<double>::quiet_NaN()};
			double ciLow{std::numeric_limits<double>::quiet_NaN()};
			double ciHigh{std::numeric_limits<double>::quiet_NaN()};
			double pValue{std::numeric_limits<double>::quiet_NaN()};
		};

		///
		/// Compares an experiment result with a given baseline result on microseconds per iteration.
		///
		/// The verdict is the first that applies: Baseline (the experiment result belongs to a baseline experiment), Failed
		/// (either result failed), NoBaseline (baseline is null), InsufficientSamples (either side has fewer than
		/// MinimumSamples), Unmeasurable (either median is zero), Faster (p < alpha and ciHigh < 1), Slower (p < alpha and
		/// ciLow > 1), and otherwise Indistinguishable. The ratio is experiment over baseline, so a value below 1 is faster.
		///
		CELERO_EXPORT ComparisonResult Compare(const ExperimentResult& experiment, const ExperimentResult* baseline,
											   const ComparisonOptions& options);

		///
		/// Compares an experiment result with the result of its benchmark's baseline for the same problem space value.
		///
		CELERO_EXPORT ComparisonResult Compare(const ExperimentResult& experiment, const ComparisonOptions& options);
	} // namespace comparison
} // namespace celero
