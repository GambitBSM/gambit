//   GAMBIT: Global and Modular BSM Inference Tool
//   *********************************************
///  \file
///
///  ColliderBit Monte Carlo convergence routines.
///
///  *********************************************
///
///  Authors (add name and date if you modify):
///
///  \author Pat Scott
///          (p.scott@imperial.ac.uk)
///  \date 2018 Jan
///  \date 2019 Jan
///
///  \author Anders Kvellestad
///          (anders.kvellestad@fys.uio.no)
///  \date 2018 May
///
///  *********************************************

#ifndef __MC_convergence_hpp__
#define __MC_convergence_hpp__

#include <cmath>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace Gambit
{
  namespace ColliderBit
  {

    /// Forward declaration
    class AnalysisContainer;
    struct AnalysisData;

    /// Type for holding Monte Carlo convergence settings
    struct convergence_settings
    {
      double target_stat;
      bool stop_at_sys;
      bool all_analyses_must_converge;
      bool all_SR_must_converge;

      /// Test the signal and variances summed over all workers for one SR.
      bool sr_converged(double signal, double stat_variance, double sys_variance) const
      {
        if (!std::isfinite(signal) || !std::isfinite(stat_variance) || !std::isfinite(sys_variance)) return false;

        // Preserve the empty-SR convention without treating signed cancellations as empty.
        if (signal == 0.0) return stat_variance == 0.0 && target_stat >= 1.0;
        if (stat_variance <= 0.0) return false;

        const double relative_error = std::sqrt(stat_variance) / std::abs(signal);
        return relative_error <= target_stat || (stop_at_sys && stat_variance <= sys_variance);
      }
    };

    /// Per-thread results for one convergence check of one collider.
    class MC_convergence_checker
    {
      private:

        /// The analyses own the results until the next event batch.
        using AnalysisKey = std::pair<std::string, std::string>;  // detector, analysis
        using ThreadResults = std::map<AnalysisKey, const AnalysisData*>;
        std::vector<ThreadResults> results;

      public:

        /// Prepare one slot per event worker before collecting any detectors.
        void begin_batch(int n_threads);

        /// Each worker records its own analyses during COLLECT_CONVERGENCE_DATA.
        void update(const std::string& detector, const AnalysisContainer& container);

        /// Consume the collected results once, after all workers have finished.
        bool achieved(const convergence_settings& settings,
                      const std::map<std::string, std::vector<std::string>>& detector_analyses);
    };

  }
}

#endif
