//   GAMBIT: Global and Modular BSM Inference Tool
//   *********************************************
///  \file
///
///  Functions of ColliderBit event loop.
///
///  *********************************************
///
///  Authors (add name and date if you modify):
///
///  \author Abram Krislock
///          (a.m.b.krislock@fys.uio.no)
///
///  \author Aldo Saavedra
///
///  \author Andy Buckley
///
///  \author Chris Rogan
///          (crogan@cern.ch)
///  \date 2014 Aug
///  \date 2015 May
///
///  \author Pat Scott
///          (p.scott@imperial.ac.uk)
///  \date 2015 Jul
///  \date 2018 Jan
///  \date 2019 Jan
///
///  \author Anders Kvellestad
///          (anders.kvellestad@fys.uio.no)
///  \date   2017 March
///  \date   2018 Jan
///  \date   2018 May
///
///  \author Tomas Gonzalo
///          (tomas.gonzalo@kit.edu)
///  \date 2023 Aug
///
///  \author Pengxuan Zhu
///  \date 2026 Oct
///
///  *********************************************

#include "gambit/Elements/gambit_module_headers.hpp"
#include "gambit/ColliderBit/ColliderBit_eventloop.hpp"
#include "gambit/ColliderBit/PoissonCalculators.hpp"
#include "gambit/ColliderBit/analyses/Analysis.hpp"

#include <algorithm>
#include <atomic>
#include <stdexcept>
#include <unistd.h>

// #define COLLIDERBIT_DEBUG
#define DEBUG_PREFIX "DEBUG: OMP thread " << omp_get_thread_num() << ":  " << __FILE__ << ":" << __LINE__ << ":  "

namespace Gambit
{

  namespace ColliderBit
  {

    /// Calculate the required number of MC events
    /// Currently can pick between fixed, or provide the mean and pull from a Poisson
    int calc_N_MC(std::string method, double n_mc_mean)
    {
      if (method == "UMVUE")
      {
        return Gambit::ColliderBit::PoissonCalculators::umvue_draw_n_mc_threadsafe(n_mc_mean);
      }
      else
      {
        // default to fixed
        return n_mc_mean;
      }
    }


    /// Get the maximum luminosity required for any analysis in a given collider
    double GetMaxLumi(const std::vector<str>& analyses)
    {
      AnalysisContainer Container;

      try
      {
        Container.init(analyses);
      }
      catch (std::runtime_error& e)
      {
        ColliderBit_error().raise(LOCAL_INFO,"Failed to initialise Analysis Containers in GetMaxLumi.");
      }

      // Loop over all analyses and get the maximum luminosity
      double max_lumi = 0.0;
      if (Container.has_analyses())
      {
        for (auto& analysis_pointer_pair : Container.get_current_analyses_map())
        {
          double lumi = analysis_pointer_pair.second->luminosity();
          if (lumi > max_lumi) {max_lumi = lumi;}
        }
      }

      return max_lumi;
    }


    // A new thread can reuse an old system thread ID, but has new thread-local detectors.
    static std::size_t analysis_worker_id()
    {
      static std::atomic<std::size_t> next_id{0};
      static thread_local const std::size_t id = next_id.fetch_add(1, std::memory_order_relaxed);
      return id;
    }

    /// LHC Loop Manager
    void operateLHCLoop(MCLoopInfo& result)
    {
      using namespace Pipes::operateLHCLoop;
      static std::streambuf *coutbuf = std::cout.rdbuf(); // save cout buffer for running the loop quietly

      // A failed search or backend call can bypass COLLIDER_FINALIZE. Release
      // surviving Rivet handlers on normal return and exception unwinding,
      // before process exit destroys the backend's thread-local log maps.
      struct LoopCleanup
      {
        std::streambuf* saved_cout;
        MCLoopInfo& loop;
        ~LoopCleanup()
        {
          loop.analysis_workers.clear();
          clear_rivet_measurements();
          std::cout.rdbuf(saved_cout);
        }
      } cleanup{coutbuf, result};

      // CBS has already counted the input. A consumed event cannot be replaced.
      const bool require_complete_input = runOptions->getValueOrDef<bool>(false, "require_complete_input");

      // An exception must be handled by the worker which threw it before the
      // OpenMP region ends. Deliver diagnostics via the existing main-thread
      // error pipe, rather than allowing OpenMP to call std::terminate.
      const auto request_iteration_error = [&](int iteration, const str& message)
      {
        result.cancel_event_batch();
        piped_errors.request(LOCAL_INFO, "ColliderBit collider '" + result.current_collider()
          + "', iteration " + std::to_string(iteration) + ", thread "
          + std::to_string(omp_get_thread_num()) + ": " + message);
      };
      const auto execute_parallel_iteration = [&](int iteration)
      {
        MCLoopInfo::analysis_started = false;
        try { Loop::executeIteration(iteration); }
        catch (const std::domain_error& error)
        {
          if (iteration <= 0 || require_complete_input) request_iteration_error(iteration, error.what());
          else if (MCLoopInfo::analysis_started)
          {
            // Earlier analyses may already have filled counters for this event.
            result.cancel_event_batch();
            piped_invalid_point.request("ColliderBit analysis failed for " + result.current_collider()
              + ", iteration " + std::to_string(iteration) + ": " + error.what());
          }
          else result.reject_event(iteration);
        }
        catch (const std::exception& error) { request_iteration_error(iteration, error.what()); }
        catch (int code) { request_iteration_error(iteration, "integer exception " + std::to_string(code)); }
        catch (...) { request_iteration_error(iteration, "unknown non-standard exception"); }
      };

      // Inspect the pipes only after the team joins. Even a non-fatal error
      // policy cannot make an incomplete pre-counted input publishable.
      const auto check_iteration_status = [&]()
      {
        const bool failed = piped_errors.inquire();
        piped_warnings.check(ColliderBit_warning());
        piped_errors.check(ColliderBit_error());
        piped_invalid_point.check();
        if (result.batch_cancelled || (failed && require_complete_input))
          throw std::runtime_error("Incomplete event processing for " + result.current_collider());
      };

      #ifdef COLLIDERBIT_DEBUG
        cout << DEBUG_PREFIX << endl;
        cout << DEBUG_PREFIX << "~~~~ New point! ~~~~" << endl;
      #endif

      // Retrieve run options from the YAML file (or standalone code)
      static bool first = true;
      static bool silenceLoop;
      static std::map<str,int> min_nEvents;
      static std::map<str,int> max_nEvents;
      static std::map<str,int> stoppingres;
      static std::map<str,bool> run_convergence_checks;
      static std::map<str,bool> show_event_progress;
      static std::map<str,str> event_progress_label;
      static std::map<str,bool> fixed_nEvents;
      if (first)
      {
        const auto& legacy = Pipes::CollectAnalyses::runOptions;
        const bool legacy_cutflows = !legacy.isNull() && cutflow_requested(*legacy);
        result.check_cutflow = cutflow_requested(*runOptions, legacy_cutflows);
        if (!result.check_cutflow && legacy_cutflows)
          throw std::invalid_argument("Conflicting cutflow options in RunMC and CollectAnalyses");

        // Should we silence stdout during the loop?
        silenceLoop = runOptions->getValueOrDef<bool>(true, "silenceLoop");

        // Retrieve all collider names form the YAML options
        result.collider_names = runOptions->getValueOrDef<std::vector<str>>(std::vector<str>(), "use_colliders");
        if ((result.collider_names).size() == 0)
        {
          ColliderBit_error().set_fatal(true); // This one must regarded fatal since there is something wrong in the user input
          ColliderBit_error().raise(LOCAL_INFO,"Cannot find any collider names in use_colliders option for operateLHCLoop. Please correct your YAML file.");
        }


        // Retrieve the options for each collider.
        for (auto& collider : result.collider_names)
        {
          Options colOptions(runOptions->getValue<YAML::Node>(collider));

          result.analyses[collider]                                       = colOptions.getValueOrDef<std::vector<str>>(std::vector<str>(), "analyses");
          // Check that the analyses all correspond to actual ColliderBit analyses, and sort them into separate maps for each detector.
          auto& detectors = result.detector_analyses[collider];
          for (const str& analysis : result.analyses.at(collider))
          {
            detectors[getDetector(analysis)].push_back(analysis);
          }

          // Each collider selects either a fixed upper limit or a mean event count.
          fixed_nEvents[collider] = colOptions.hasKey("max_nEvents");

          // Check that the nEvents options given make sense.
          if (  (colOptions.hasKey("mean_nEvents") and colOptions.hasKey("mean_relative_nEvents"))
             or (colOptions.hasKey("mean_nEvents") and colOptions.hasKey("max_nEvents"))
             or (colOptions.hasKey("max_nEvents")  and colOptions.hasKey("mean_relative_nEvents")))
          {
            ColliderBit_error().set_fatal(true); // This one must regarded fatal since there is something wrong in the user input
            ColliderBit_error().raise(LOCAL_INFO,"Options mean_nEvents, mean_relative_nEvents and max_nEvents must not be used together for collider"
                                                 +collider+". Please correct your YAML file.");
          }

          min_nEvents[collider]                                           = colOptions.getValueOrDef<int>(10000, "min_nEvents");
          max_nEvents[collider]                                           = colOptions.getValueOrDef<int>(10000, "max_nEvents");
          double mean_nEvents                                             = colOptions.getValueOrDef<double>(10000, "mean_nEvents");
          result.ratio_MC_expected[collider]                              = colOptions.getValueOrDef<double>(1.0, "mean_relative_nEvents");
          result.estimator                                                = colOptions.getValueOrDef<std::string>("MLE", "poisson_like_estimator"); 

          // Check that the nEvents options given make sense.
          if (fixed_nEvents.at(collider) and min_nEvents.at(collider) > max_nEvents.at(collider))
          {
            ColliderBit_error().set_fatal(true); // This one must regarded fatal since there is something wrong in the user input
            ColliderBit_error().raise(LOCAL_INFO,"Option min_nEvents is greater than corresponding max_nEvents for collider "
                                                 +collider+". Please correct your YAML file.");
          }

          // In the case of a relative number of events, set mean_nEvents based on expected nEvents
          if (colOptions.hasKey("mean_relative_nEvents"))
          {
            double max_lumi = GetMaxLumi(result.analyses.at(collider));
            std::map<std::string, xsec_container> xsec_map = *Dep::InitialTotalCrossSection;
            double xsec = xsec_map[collider].xsec();
            // Update the collider
            mean_nEvents = max_lumi * xsec * result.ratio_MC_expected[collider];

            #ifdef COLLIDERBIT_DEBUG
              // Check for zero events
              if (mean_nEvents == 0)
              {
                cout << DEBUG_PREFIX << "Zero events predicted for collider " + collider + ". Perhaps consider a cross-section veto." << endl;
              }
            #endif
          }

          result.mean_nEvents                                             = mean_nEvents;
          result.desired_nEvents[collider]                                = calc_N_MC(result.estimator, mean_nEvents);
          run_convergence_checks[collider]                                = colOptions.getValueOrDef<bool>(true, "run_convergence_checks");
          if (run_convergence_checks.at(collider))
          {
            // Preserve legacy behaviour when convergence checks are enabled:
            // target_fractional_uncert must be explicitly provided.
            result.convergence_options[collider].target_stat              = colOptions.getValue<double>("target_fractional_uncert");
          }
          else
          {
            // For explicit no-convergence runs (CBS policy), this value is unused.
            result.convergence_options[collider].target_stat              = colOptions.getValueOrDef<double>(0.30, "target_fractional_uncert");
          }
          result.convergence_options[collider].stop_at_sys                = colOptions.getValueOrDef<bool>(true, "halt_when_systematic_dominated");
          result.convergence_options[collider].all_analyses_must_converge = colOptions.getValueOrDef<bool>(false, "all_analyses_must_converge");
          result.convergence_options[collider].all_SR_must_converge       = colOptions.getValueOrDef<bool>(false, "all_SR_must_converge");
          result.maxFailedEvents[collider]                                = colOptions.getValueOrDef<int>(1, "maxFailedEvents");
          result.invalidate_failed_points[collider]                       = colOptions.getValueOrDef<bool>(false, "invalidate_failed_points");
          stoppingres[collider]                                           = colOptions.getValueOrDef<int>(200, "events_between_convergence_checks");
          show_event_progress[collider]                                   = colOptions.getValueOrDef<bool>(false, "show_event_progress");
          event_progress_label[collider]                                  = colOptions.getValueOrDef<str>(collider, "event_progress_label");
          result.event_count[collider]                                    = 0;

          // In the case of using the UMVUE estimator, override some options
          if (result.estimator == "UMVUE")
          {
            if (fixed_nEvents.at(collider))
            {
              ColliderBit_error().set_fatal(true); // This one must regarded fatal since there is something wrong in the user input
              ColliderBit_error().raise(LOCAL_INFO,"Options min_nEvents and max_nEvents should not be used for the UMVUE estimator for collider "
                                                   +collider+". Please correct your YAML file.");
            }

            // Process the whole sample in one batch without overflowing the iteration range.
            stoppingres[collider] = result.desired_nEvents[collider];
          }
        }
        first = false;
      }

      // Do the base-level initialisation
      Loop::executeIteration(BASE_INIT);

      // Mute stdout during the loop if requested
      if (silenceLoop) std::cout.rdbuf(0);

      // For every collider requested in the yaml file:
      for (auto& collider : result.collider_names)
      {

        const bool use_live_progress = show_event_progress.at(collider);
        const bool progress_is_interactive = use_live_progress && ::isatty(STDOUT_FILENO);
        bool progress_line_active = false;

        // Discard worker registrations and stop flags from the previous collider.
        result.reset_flags();

        // Update the collider
        result.set_current_collider(collider);

        const bool use_fixed_limit = fixed_nEvents.at(collider);
        const int event_limit = use_fixed_limit ? max_nEvents.at(collider) : result.desired_nEvents.at(collider);
        const int batch_size = stoppingres.at(collider);
        result.completed_event_ids[collider].clear();
        result.store_event_ids = false;
        result.current_event_count() = 0;

        #ifdef COLLIDERBIT_DEBUG
          cout << DEBUG_PREFIX << "operateLHCLoop: Current collider is " << collider << "." << endl;
        #endif

        piped_invalid_point.check();
        Loop::reset();

        // Do the single-thread part of the collider initialization
        #ifdef COLLIDERBIT_DEBUG
          cout << DEBUG_PREFIX << "operateLHCLoop: Will execute COLLIDER_INIT" << endl;
        #endif
        Loop::executeIteration(COLLIDER_INIT);
        check_iteration_status();

        // Allocate slots before the parallel region. Only the actual team is
        // registered, including workers which will receive no events.
        const int capacity = omp_get_max_threads();
        std::vector<std::size_t> worker_ids(capacity);
        for (const auto& detector : result.detector_analyses.at(collider))
          result.analysis_workers[detector.first].resize(capacity, nullptr);

        int analysis_threads = 1;
        #pragma omp parallel
        {
          #pragma omp master
          { analysis_threads = omp_get_num_threads(); }
          worker_ids[omp_get_thread_num()] = analysis_worker_id();
          execute_parallel_iteration(COLLIDER_INIT_OMP);
        }
        check_iteration_status();
        for (auto& detector : result.analysis_workers)
        {
          detector.second.resize(analysis_threads);
          if (std::find(detector.second.begin(), detector.second.end(), nullptr) != detector.second.end())
            throw std::runtime_error("Missing analysis worker for " + collider + "/" + detector.first);
        }

        // Functor slots use the OpenMP index, while BuckFast objects are thread-local.
        // Check both before any worker touches its slot in a subsequent region.
        const auto run_on_analysis_team = [&](const auto& work)
        {
          bool mismatch = false;
          #pragma omp parallel num_threads(analysis_threads)
          {
            if (omp_get_num_threads() != analysis_threads ||
                worker_ids[omp_get_thread_num()] != analysis_worker_id())
            {
              #pragma omp atomic write
              mismatch = true;
            }
            #pragma omp barrier
            if (!mismatch) work();
          }
          if (mismatch)
            throw std::runtime_error("OpenMP analysis team changed during " + collider);
          check_iteration_status();
        };

        Loop::executeIteration(XSEC_CALCULATION);
        check_iteration_status();
        run_on_analysis_team([&]() { execute_parallel_iteration(START_SUBPROCESS); });

        int batch_target = 0;
        while (result.current_event_count() < event_limit && !*Loop::done)
        {
          // Replace rejected events before moving the next convergence check.
          if (result.current_event_count() == batch_target)
            batch_target += std::min(batch_size, event_limit - batch_target);
          result.begin_event_batch(batch_target - result.current_event_count());
          run_on_analysis_team([&]()
          {
            while (true)
            {
              // Analyses can report errors directly through Piped_exceptions::request.
              int iteration = 0;
              #pragma omp critical (GAMBIT_piped_exception)
              {
                if (!piped_errors.inquire()) iteration = result.claim_event();
              }
              if (!iteration) break;
              execute_parallel_iteration(iteration);
            }
          });
          const bool stopped = result.finish_event_batch(*Loop::done, require_complete_input);

          if (use_live_progress)
          {
            if (silenceLoop) std::cout.rdbuf(coutbuf);
            cout << (progress_is_interactive ? "\r" : "")
                 << event_progress_label.at(collider) << ": analysed "
                 << result.current_event_count() << " events";
            if (progress_is_interactive)
            {
              cout << std::flush;
              progress_line_active = true;
            }
            else
            {
              cout << endl;
            }
            if (silenceLoop) std::cout.rdbuf(0);
          }

          if (stopped) break;
          if (result.current_event_count() < batch_target) continue;

          // Don't bother with convergence stuff if we haven't passed the minimum number of events yet.
          // Only do this if we are using a fixed number of events.
          if (run_convergence_checks.at(collider) and use_fixed_limit and result.current_event_count() >= min_nEvents.at(collider))
          {
            result.convergence.begin_batch(analysis_threads);
            run_on_analysis_team([&]() { execute_parallel_iteration(COLLECT_CONVERGENCE_DATA); });
            Loop::executeIteration(CHECK_CONVERGENCE);
            check_iteration_status();

            // All detectors share the event sample and therefore one stopping decision.
            if (result.convergence.achieved(result.current_convergence_options(),
                                            result.detector_analyses.at(collider))) break;
          }

        }

        #ifdef COLLIDERBIT_DEBUG
          cerr << DEBUG_PREFIX << "Final event count: current_event_count() = " << result.current_event_count() << endl;
        #endif

        if (require_complete_input && result.current_event_count() != event_limit)
          throw std::runtime_error("Input event count mismatch before merging " + collider);
        run_on_analysis_team([&]() { execute_parallel_iteration(END_SUBPROCESS); });
        result.analysis_workers.clear();

        // End the progress line before finalizers (notably Python/Contur)
        // write their own output, including when finalization raises an error.
        if (progress_line_active)
        {
          if (silenceLoop) std::cout.rdbuf(coutbuf);
          cout << endl;
          if (silenceLoop) std::cout.rdbuf(0);
          progress_line_active = false;
        }

        Loop::executeIteration(COLLIDER_FINALIZE);

        check_iteration_status();
      }

      // Nicely thank the loop for being quiet, and restore everyone's vocal chords
      if (silenceLoop) std::cout.rdbuf(coutbuf);

      Loop::executeIteration(BASE_FINALIZE);

      check_iteration_status();
    }


    /// Store some information about the event generation
    void getLHCEventLoopInfo(map_str_dbl& result)
    {
      using namespace Pipes::getLHCEventLoopInfo;
      result.clear();
      result["did_event_generation"] = double(Dep::RunMC->event_generation_began);
      result["too_many_failed_events"] = double(Dep::RunMC->exceeded_maxFailedEvents);
      for (auto& name : Dep::RunMC->collider_names)
      {
        result["event_count_" + name] = Dep::RunMC->event_count.at(name);
      }
    }


    /// Loop over all analyses and collect them in one place
    void CollectAnalyses(AnalysisDataPointers& result)
    {
      using namespace Pipes::CollectAnalyses;
      static bool first = true;
      static bool print_cutflows;
      static bool normalized_cutflows;
      static CutflowReferences references;

      // Start with an empty vector
      result.clear();

      #ifdef COLLIDERBIT_DEBUG
        cout << DEBUG_PREFIX << "CollectAnalyses: Dep::ATLASAnalysisNumbers->size()    = " << Dep::ATLASAnalysisNumbers->size() << endl;
        cout << DEBUG_PREFIX << "CollectAnalyses: Dep::CMSAnalysisNumbers->size()      = " << Dep::CMSAnalysisNumbers->size() << endl;
        cout << DEBUG_PREFIX << "CollectAnalyses: Dep::IdentityAnalysisNumbers->size() = " << Dep::IdentityAnalysisNumbers->size() << endl;
      #endif

      // Add results
      if (Dep::ATLASAnalysisNumbers->size() != 0) result.insert(result.end(), Dep::ATLASAnalysisNumbers->begin(), Dep::ATLASAnalysisNumbers->end());
      if (Dep::CMSAnalysisNumbers->size() != 0) result.insert(result.end(), Dep::CMSAnalysisNumbers->begin(), Dep::CMSAnalysisNumbers->end());
      if (Dep::IdentityAnalysisNumbers->size() != 0) result.insert(result.end(), Dep::IdentityAnalysisNumbers->begin(), Dep::IdentityAnalysisNumbers->end());

      // When first called, check that all analyses contain at least one signal region.
      if (first)
      {
        const auto& loop = Pipes::operateLHCLoop::runOptions;
        const bool requested = !loop.isNull() && cutflow_requested(*loop);
        const bool display = !loop.isNull() && loop->getValueOrDef<bool>(requested, "print_cutflows");
        print_cutflows = runOptions->getValueOrDef<bool>(
          runOptions->getValueOrDef<bool>(display, "check_cutflow"), "print_cutflows");
        normalized_cutflows = runOptions->getValueOrDef<bool>(
          !loop.isNull() && loop->getValueOrDef<bool>(requested, "normalized_cutflows"), "normalized_cutflows");
        if (print_cutflows)
          references = cutflow_references(runOptions->hasKey("cutflow_references") || loop.isNull()
                                          ? *runOptions : *loop);

        // Loop over all AnalysisData pointers
        for (auto& adp : result)
        {
          if (adp->size() == 0)
          {
            str errmsg;
            errmsg = "The analysis " + adp->analysis_name + " has no signal regions.";
            ColliderBit_error().raise(LOCAL_INFO, errmsg);
          }
        }
        first = false;
      }

      // Print cutflows of analyses
      if(print_cutflows)
      {
        validate_cutflow_references(references, result);
        std::cout << "Cutflows" << std::endl;
        std::cout << "========" << std::endl;
        for(auto& adp : result)
        {
          if (!adp->cutflows) continue;
          std::cout << adp->analysis_name << std::endl;
          std::cout << "-----------------" << std::endl;

          ColliderBit::print_cutflows(std::cout, *adp->cutflows, adp->analysis_name, references, normalized_cutflows);
        }
      }

      // #ifdef COLLIDERBIT_DEBUG
      //   cout << DEBUG_PREFIX << "CollectAnalyses: Current size of 'result': " << result.size() << endl;
      //   if (result.size() > 0)
      //   {
      //     cout << DEBUG_PREFIX << "CollectAnalyses: Will loop through 'result'..." << endl;
      //     for (auto& adp : result)
      //     {
      //       cout << DEBUG_PREFIX << "CollectAnalyses: 'result' contains AnalysisData pointer to " << adp << endl;
      //       cout << DEBUG_PREFIX << "CollectAnalyses: -- Will now loop over all signal regions in " << adp << endl;
      //       for (auto& sr : adp->srdata)
      //       {
      //         cout << DEBUG_PREFIX << "CollectAnalyses: -- " << adp << " contains signal region: " << sr.sr_label << ", n_sig_MC = " << sr.n_sig_MC << ", n_sig_scaled = " << n_sig_scaled << endl;
      //       }
      //       cout << DEBUG_PREFIX << "CollectAnalyses: -- Done looping over signal regions in " << adp << endl;
      //     }
      //     cout << DEBUG_PREFIX << "CollectAnalyses: ...Done looping through 'result'." << endl;
      //   }
      // #endif
    }


  }

}
