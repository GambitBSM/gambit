//   GAMBIT: Global and Modular BSM Inference Tool
//   *********************************************
///  \file
///
///  Type for holding event loop information.
///
///  *********************************************
///
///  Authors (add name if you modify):
///
///  \author Pat Scott
///          (p.scott@imperial.ac.uk)
///  \date 2019 Jan
///
///  \author Pengxuan Zhu
///  \date 2026 Oct
///
///  *********************************************


#pragma once

#include <vector>
#include <set>
#include "gambit/Utils/util_types.hpp"
#include "gambit/ColliderBit/MC_convergence.hpp"

namespace Gambit
{

  namespace ColliderBit
  {

    class AnalysisContainer;

    /// @brief Container for event loop status data and settings
    struct MCLoopInfo
    {

      // Event generation has been bypassed: Default = false
      bool event_gen_BYPASS = false;

      /// Event generation has started
      bool event_generation_began = false;

      /// Maximum allowed number of failed events has been reached
      mutable bool exceeded_maxFailedEvents = false;

      /// End of the input stream was reported by a reader.
      mutable bool end_of_event_file = false;

      /// The names of all colliders
      std::vector<str> collider_names;

      /// Maximum allowable number of failed events before MC loop is terminated for each collider
      std::map<str,int> maxFailedEvents;

      /// Invalidate points where number of failed events > maxFailedEvents? One bool for each collider
      std::map<str,bool> invalidate_failed_points;

      /// Number of events generated for each collider
      mutable std::map<str,int> event_count;

      /// Iteration IDs for events that completed the nested loop, per collider.
      std::map<str,std::vector<unsigned int>> completed_event_ids;
      mutable bool batch_cancelled = false;

      /// Non-owning slots for this collider, indexed by detector and active worker.
      mutable std::map<str, std::vector<AnalysisContainer*>> analysis_workers;
      mutable bool store_event_ids = false;
      bool check_cutflow = false;

      struct InputFileStatistics
      {
        long long n_events = 0;
        double sum_weights = 0.0;
        double sum_weights2 = 0.0;
      };
      struct InputEventSource
      {
        int iteration;
        str file;
        long long file_event_index;
        int original_event_number;
      };
      /// Populated by the normalised HepMC input stream under its read lock.
      mutable std::map<str, InputFileStatistics> input_file_statistics;
      mutable std::vector<InputEventSource> input_event_sources;
      mutable std::vector<str> rivet_analyses;
      mutable int contur_evaluations = 0;

      /// Working data shared by the nested detector functions for the current batch.
      mutable MC_convergence_checker convergence;

      /// Convergence options for each collider
      std::map<str,convergence_settings> convergence_options;

      /// Likelihood estimator
      std::string estimator;

      /// Ratio of nMC to nExpected (see UMVUE estimator)
      std::map<str, double> ratio_MC_expected;

      /// Number of mean MC events to simulate for a given parameter point for each collider
      /// This will not necessarily be the same as the number simulated
      int mean_nEvents;

      /// Number of MC events to simulate for a given parameter point for each collider
      std::map<str, int> desired_nEvents;

      /// Analysis list for each collider
      std::map<str,std::vector<str>> analyses;

      /// Analysis list for each detector of each collider
      std::map<str,std::map<str,std::vector<str>>> detector_analyses;

      /// Set the current collider
      void set_current_collider(str&);

      /// Get the current collider
      const str& current_collider() const;

      /// Get maximum allowable number of failed events before MC loop is terminated for the current collider
      const int& current_maxFailedEvents() const;
      /// Get/set maximum allowable number of failed events before MC loop is terminated for the current collider
      int& current_maxFailedEvents();

      /// Get invalidate_failed_points bool for the current collider
      const bool& current_invalidate_failed_points() const;
      /// Get/set invalidate_failed_points for the current collider
      bool& current_invalidate_failed_points();

      /// Get the number of events generated for the current collider
      const int& current_event_count() const;
      /// Get/set the number of events generated for the current collider
      int& current_event_count();

      /// Get the set of convergence options for the current collider
      const convergence_settings& current_convergence_options() const;
      /// Get/set the set of convergence options for the current collider
      convergence_settings& current_convergence_options();

      /// Get the set of analyses for the current collider
      const std::vector<str>& current_analyses() const;
      /// Get/set the set of analyses for the current collider
      std::vector<str>& current_analyses();

      /// Get the set of analyses for the current collider and a given detector
      const std::vector<str>& current_analyses_for(const str&) const;
      /// Get/set the set of analyses for the current collider and a given detector
      std::vector<str>& current_analyses_for(const str&);

      /// Query whether any analyses exist for a given detector for the current collider
      bool current_analyses_exist_for(const str&) const;

      /// The loop manager opens a batch and commits its count after the team joins.
      void begin_event_batch(int requested);
      bool finish_event_batch(bool loop_done, bool require_complete_input);

      /// Workers reserve one ID at a time, returning zero when stopped.
      int claim_event();
      void cancel_event_batch() const;
      /// Count one Pythia failure. Return true when the collider must stop.
      bool report_generation_failure(int iteration) const;
      void report_end_of_event_file(int iteration) const;
      void reject_event(int iteration) const;

      /// A domain error is only recoverable before this worker starts analysis.
      static thread_local bool analysis_started;

      /// Reset per-collider worker and scheduling state
      void reset_flags();

      private:

        // Attempts have unique IDs, including rejected events. Only rejections
        // need storage when accepted-event recording is disabled.
        mutable int failed_events = 0;
        int batch_start = 0;
        int last_claimed = 0;
        int batch_limit = 0;
        mutable std::set<int> rejected_event_ids;

        /// The name of the current collider
        str _current_collider;

        /// Iterator to the current maxFailedEvents
        std::map<str,int>::iterator _current_maxFailedEvents_it;

        /// Iterator to the current invalidate_failed_points
        std::map<str,bool>::iterator _current_invalidate_failed_points_it;

        /// Iterator to the current event count
        std::map<str,int>::iterator _current_event_count_it;

        /// Iterator to the current set of convergence options
        std::map<str,convergence_settings>::iterator _current_convergence_options_it;

        /// Iterator to the current set of analyses
        std::map<str,std::vector<str>>::iterator _current_analyses_it;

        /// Iterator to the current set of analyses sorted by detector
        std::map<str,std::map<str,std::vector<str>>>::iterator _current_detector_analyses_it;

    };

  }
}

