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

#include <cmath>
#include <iostream>
#include <string>
#include <omp.h>
#include "gambit/ColliderBit/MC_convergence.hpp"
#include "gambit/ColliderBit/analyses/AnalysisContainer.hpp"
#include "gambit/ColliderBit/analyses/Analysis.hpp"
#include "gambit/Utils/standalone_error_handlers.hpp"

// #define COLLIDERBIT_DEBUG

namespace Gambit
{
  namespace ColliderBit
  {

    void MC_convergence_checker::begin_batch(int n_threads)
    {
      results.clear();
      results.resize(n_threads);
    }

    void MC_convergence_checker::update(const str& detector, const AnalysisContainer& container)
    {
      auto& worker = results.at(omp_get_thread_num());
      for (const auto& analysis : container.get_current_analyses_map())
      {
        worker[{detector, analysis.first}] = &analysis.second->get_results();
      }
    }

    bool MC_convergence_checker::achieved(const convergence_settings& settings,
                                          const std::map<str, std::vector<str>>& detector_analyses)
    {
      // Release the borrowed views before the next batch can change the results.
      std::vector<ThreadResults> batch;
      batch.swap(results);
      if (batch.empty()) return false;

      bool have_analyses = false;
      bool converged = settings.all_analyses_must_converge;
      std::vector<const AnalysisData*> workers;
      workers.reserve(batch.size());

      for (const auto& detector : detector_analyses)
      {
        for (const str& name : detector.second)
        {
          const AnalysisKey key{detector.first, name};
          workers.clear();
          for (std::size_t t = 0; t < batch.size(); ++t)
          {
            const auto it = batch[t].find(key);
            if (it == batch[t].end())
            {
              utils_error().forced_throw(LOCAL_INFO, "Missing MC convergence data for " + detector.first + "/"
                                         + name + " on thread " + std::to_string(t) + ".");
            }
            workers.push_back(it->second);
          }

          const AnalysisData& reference = *workers.front();
          if (reference.empty())
            utils_error().forced_throw(LOCAL_INFO, "No signal regions for MC convergence in " + name + ".");
          for (const AnalysisData* data : workers)
          {
            if (data->size() != reference.size())
              utils_error().forced_throw(LOCAL_INFO, "Inconsistent SR counts across threads for " + name + ".");
          }

          // Indices are local to this analysis. Check the full layout even if one SR suffices.
          bool analysis_converged = settings.all_SR_must_converge;
          for (std::size_t i = 0; i < reference.size(); ++i)
          {
            const auto& sr = reference[i];
            double total_signal = 0.0;
            for (const AnalysisData* data : workers)
            {
              const auto& contribution = (*data)[i];
              if (contribution.sr_label != sr.sr_label)
                utils_error().forced_throw(LOCAL_INFO, "Inconsistent SR labels across threads for " + name + ".");
              total_signal += contribution.n_sig_MC;
            }

            // Keep the counting criterion and the existing zero-count convention.
            bool sr_converged = total_signal == 0.0 && settings.target_stat >= 1.0;
            if (total_signal > 0.0 && std::isfinite(total_signal))
            {
              const double stat = std::sqrt(total_signal);
              sr_converged = 1.0 / stat <= settings.target_stat
                || (settings.stop_at_sys && stat <= sr.n_sig_MC_sys);
            }

            #ifdef COLLIDERBIT_DEBUG
              std::cerr << "DEBUG: MC convergence " << detector.first << "/" << name << "/" << sr.sr_label
                        << " signal: " << total_signal << " converged: " << sr_converged << std::endl;
            #endif

            if (settings.all_SR_must_converge) analysis_converged = analysis_converged && sr_converged;
            else analysis_converged = analysis_converged || sr_converged;
          }

          have_analyses = true;
          if (settings.all_analyses_must_converge) converged = converged && analysis_converged;
          else converged = converged || analysis_converged;
        }
      }
      return have_analyses && converged;
    }

  }
}
