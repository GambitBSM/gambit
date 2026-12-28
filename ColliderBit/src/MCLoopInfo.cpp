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


#include "gambit/ColliderBit/MCLoopInfo.hpp"
#include "gambit/Utils/standalone_error_handlers.hpp"

#include <limits>
#include <mutex>
#include <stdexcept>


namespace Gambit
{

  namespace ColliderBit
  {

    // Only workers need this lock. The loop manager opens and closes batches
    // outside the parallel region. A lock guard also releases on allocation failure.
    static std::mutex event_batch_mutex;
    thread_local bool MCLoopInfo::analysis_started = false;

    void MCLoopInfo::begin_event_batch(int requested)
    {
      if (requested <= 0)
        throw std::runtime_error("events_between_convergence_checks must be positive for " + current_collider());
      if (last_claimed > std::numeric_limits<int>::max() - requested)
        throw std::runtime_error("Event iteration ID exhausted for " + current_collider());

      batch_start = last_claimed;
      batch_limit = batch_start + requested;
      rejected_event_ids.clear();
      event_generation_began = true;
    }

    int MCLoopInfo::claim_event()
    {
      std::lock_guard<std::mutex> lock(event_batch_mutex);
      if (batch_cancelled || end_of_event_file || exceeded_maxFailedEvents || last_claimed >= batch_limit)
        return 0;
      return ++last_claimed;
    }

    void MCLoopInfo::cancel_event_batch() const
    {
      std::lock_guard<std::mutex> lock(event_batch_mutex);
      batch_cancelled = true;
    }

    bool MCLoopInfo::report_generation_failure(int iteration) const
    {
      std::lock_guard<std::mutex> lock(event_batch_mutex);
      if (failed_events < current_maxFailedEvents())
      {
        ++failed_events;
        return false;
      }
      exceeded_maxFailedEvents = true;
      rejected_event_ids.insert(iteration);
      return true;
    }

    void MCLoopInfo::report_end_of_event_file(int iteration) const
    {
      std::lock_guard<std::mutex> lock(event_batch_mutex);
      end_of_event_file = true;
      rejected_event_ids.insert(iteration);
    }

    void MCLoopInfo::reject_event(int iteration) const
    {
      std::lock_guard<std::mutex> lock(event_batch_mutex);
      rejected_event_ids.insert(iteration);
    }

    bool MCLoopInfo::finish_event_batch(bool loop_done, bool require_complete_input)
    {
      // halt() can return normally from a nested iteration. Exclude every
      // rejected reservation exactly once, even if several workers reached EOF.
      const bool stopped = loop_done || end_of_event_file || exceeded_maxFailedEvents;
      if (batch_cancelled || (require_complete_input &&
          (stopped || last_claimed != batch_limit || !rejected_event_ids.empty())))
        throw std::runtime_error("Incomplete event batch for " + current_collider());

      if (!rejected_event_ids.empty() &&
          (*rejected_event_ids.begin() <= batch_start || *rejected_event_ids.rbegin() > last_claimed))
        throw std::runtime_error("Rejected event outside the current batch for " + current_collider());

      const int completed = last_claimed - batch_start - static_cast<int>(rejected_event_ids.size());
      if (!stopped && last_claimed == batch_start)
        throw std::runtime_error("No event was claimed for " + current_collider());

      if (store_event_ids)
      {
        auto& ids = completed_event_ids.at(current_collider());
        for (int id = batch_start; id < last_claimed; )
        {
          ++id;
          if (!rejected_event_ids.count(id)) ids.push_back(id);
        }
      }
      current_event_count() += completed;
      return stopped;
    }

    /// Reset per-collider worker and scheduling state
    void MCLoopInfo::reset_flags()
    {
      analysis_workers.clear();
      failed_events = 0;
      batch_start = last_claimed = batch_limit = 0;
      rejected_event_ids.clear();
      batch_cancelled = false;
      end_of_event_file = false;
      event_generation_began = false;
      exceeded_maxFailedEvents = false;
    }

    /// Set the current collider
    void MCLoopInfo::set_current_collider(str& col)
    {
      // Save the current collider
      _current_collider = col;

      // Save an iterator to the current maxFailedEvents
      auto it = maxFailedEvents.find(_current_collider);
      if (it == maxFailedEvents.end())
      {
        str msg = "Current collider \"" + _current_collider + "\" not found in MCLoopInfo::maxFailedEvents map.";
        utils_error().raise(LOCAL_INFO, msg);
      }
      _current_maxFailedEvents_it = it;

      // Save an iterator to the number of events generated for the current collider
      it = event_count.find(_current_collider);
      if (it == event_count.end())
      {
        str msg = "Current collider \"" + _current_collider + "\" not found in MCLoopInfo::event_count map.";
        utils_error().raise(LOCAL_INFO, msg);
      }
      _current_event_count_it = it;

      // Save an iterator to the list of analyses for the current collider
      auto jt = convergence_options.find(_current_collider);
      if (jt == convergence_options.end())
      {
        str msg = "Current collider \"" + _current_collider + "\" not found in MCLoopInfo::convergence_options map.";
        utils_error().raise(LOCAL_INFO, msg);
      }
      _current_convergence_options_it = jt;

      // Save an iterator to the list of analyses for the current collider
      auto kt = analyses.find(_current_collider);
      if (kt == analyses.end())
      {
        str msg = "Current collider \"" + _current_collider + "\" not found in MCLoopInfo::analyses map.";
        utils_error().raise(LOCAL_INFO, msg);
      }
      _current_analyses_it = kt;

      // Save an iterator to the list of analyses for the current collider, sorted by detector
      auto lt = detector_analyses.find(_current_collider);
      if (lt == detector_analyses.end())
      {
        str msg = "Current collider \"" + _current_collider + "\" not found in MCLoopInfo::detector_analyses map.";
        utils_error().raise(LOCAL_INFO, msg);
      }
      _current_detector_analyses_it = lt;

      // Save an iterator to the current invalidate_failed_points
      auto mt = invalidate_failed_points.find(_current_collider);
      if (mt == invalidate_failed_points.end())
      {
        str msg = "Current collider \"" + _current_collider + "\" not found in MCLoopInfo::invalidate_failed_points map.";
        utils_error().raise(LOCAL_INFO, msg);
      }
      _current_invalidate_failed_points_it = mt;

    }

    bool MCLoopInfo::current_analyses_exist_for(const str& detname) const
    {
      const auto& current_analyses_by_detector = _current_detector_analyses_it->second;
      auto it = current_analyses_by_detector.find(detname);
      return not (it == current_analyses_by_detector.end());
    }

    const str& MCLoopInfo::current_collider() const { return _current_collider; }

    const int& MCLoopInfo::current_maxFailedEvents() const { return _current_maxFailedEvents_it->second; }
    int& MCLoopInfo::current_maxFailedEvents() { return _current_maxFailedEvents_it->second; }

    const bool& MCLoopInfo::current_invalidate_failed_points() const { return _current_invalidate_failed_points_it->second; }
    bool& MCLoopInfo::current_invalidate_failed_points() { return _current_invalidate_failed_points_it->second; }

    const int& MCLoopInfo::current_event_count() const { return _current_event_count_it->second; }
    int& MCLoopInfo::current_event_count() { return _current_event_count_it->second; }

    const convergence_settings& MCLoopInfo::current_convergence_options() const { return _current_convergence_options_it->second; }
    convergence_settings& MCLoopInfo::current_convergence_options() { return _current_convergence_options_it->second; }

    const std::vector<str>& MCLoopInfo::current_analyses() const { return _current_analyses_it->second; }
    std::vector<str>& MCLoopInfo::current_analyses() { return _current_analyses_it->second; }

    const std::vector<str>& MCLoopInfo::current_analyses_for(const str& detname) const
    {
      if (not current_analyses_exist_for(detname)) utils_error().raise(LOCAL_INFO, "Detector "+detname);
      return _current_detector_analyses_it->second.at(detname);
    }
    std::vector<str>& MCLoopInfo::current_analyses_for(const str& detname)
    {
      if (not current_analyses_exist_for(detname)) utils_error().raise(LOCAL_INFO, "Detector "+detname);
      return _current_detector_analyses_it->second.at(detname);
    }

  }

}
