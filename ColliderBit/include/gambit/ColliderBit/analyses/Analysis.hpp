//   GAMBIT: Global and Modular BSM Inference Tool
//   *********************************************
///  \file
///
///  Class for ColliderBit analyses.
///
///  *********************************************
///
///  Authors (add name and date if you modify):
///
///  \author Abram Krislock
///          (a.m.b.krislock@fys.uio.no)
///
///  \author Andy Buckley
///          (mostlikelytobefound@facebook.com)
///
///  \author Anders Kvellestad
///          (anders.kvellestad@fys.uio.no)
///  \date often
///
///  \author Pat Scott
///          (p.scott@imperial.ac.uk)
///  \date 2019 Feb
///
///  \author Tomas Gonzalo
///          (tomas.gonzalo@kit.edu)
///  \date 2023 July, Aug
///
///  *********************************************

#pragma once

#include <memory>
#include <string>

#include "HEPUtils/Event.h"

#include "gambit/ColliderBit/analyses/AnalysisData.hpp"
#include "gambit/ColliderBit/analyses/Cutflow.hpp"

namespace Gambit
{
  typedef std::string str;

  namespace ColliderBit
  {

    /// A class for collider analyses within ColliderBit.
    class Analysis
    {

      public:

        /// Construction
        Analysis();
        /// Destruction
        virtual ~Analysis() { }

        /// Public method to reset this instance for reuse, avoiding the need for "new" or "delete".
        void reset();

        /// @name Event analysis, event number, and cross section functions:
        ///@{
        /// Analyze the event (accessed by reference).
        void analyze(const HEPUtils::Event&);
        /// Analyze the event (accessed by pointer).
        void analyze(const HEPUtils::Event*);
        /// @}

        /// Return the integrated luminosity.
        double luminosity() const;
        /// Set the integrated luminosity.
        void set_luminosity(double);
        /// Set the analysis name
        void set_analysis_name(str);
        /// Get the analysis name
        str analysis_name();
        /// Set the detector name
        void set_detector_name(str);
        /// Get the detector name
        str detector_name();
        /// Set the collider name
        void set_collider_name(str);
        // Get the collider name
        str collider_name();

        /// Get the collection of SignalRegionData for likelihood computation.
        const AnalysisData& get_results();
        /// An overload of get_results() with some additional consistency checks.
        const AnalysisData& get_results(str&);
        /// Get a (non-const!) pointer to _results.
        AnalysisData* get_results_ptr();
        /// An overload of get_results_ptr() with some additional consistency checks.
        AnalysisData* get_results_ptr(str&);
        ///@}

        // Get the collection of histograms for the analysis
        const Histograms& get_histograms();

        /// Scale by xsec per event.
        void scale(double);

        /// @name Analysis combination operations
        ///@{
        /// Add the results of another analysis to this one. Argument is not const, because the other needs to be able to gather its results if necessary.
        void add(Analysis* other);
        ///@}

        // Add progress tracking
        // Enable progress tracking
        // void enable_progress_tracking(size_t interval = 100);
        // Log progress details
        // void log_progress();

        /// Set the store_accepted_event_IDs bool for the EventCounter instances in this analysis
        void set_store_accepted_event_IDs(bool setting);

      protected:

        void defineSignalRegion(const std::string& name)
        {
          _counters[name] = EventCounter(name);
        }

        void defineSignalRegions(const std::string& base, int count)
        {
          for (int i = 1; i <= count; ++i) defineSignalRegion(base + std::to_string(i));
        }

        virtual void book_diagnostics() {}

        bool cutflow_enabled() const
        {
#ifdef CHECK_CUTFLOW
          return bool(_cutflows);
#else
          return false;
#endif
        }

        template<class Function> void when_cutflow(Function&& action)
        {
          if (cutflow_enabled()) action();
        }

        void define_cutflow(const std::string& name, const std::vector<std::string>& steps,
                            const std::vector<int>& parents = std::vector<int>())
        {
          if (!cutflow_enabled()) return;
          _cutflows->addCutflow(name, steps, parents);
        }

        void record_cut(const std::string& name, size_t step, double weight)
        {
          if (!cutflow_enabled()) return;
          if (!step) throw std::invalid_argument("The initial row is recorded by Analysis");
          (*_cutflows)[name].fill(step, weight);
        }

        void record_all(size_t step, double weight)
        {
          if (!cutflow_enabled()) return;
          if (!step) throw std::invalid_argument("The initial row is recorded by Analysis");
          for (auto& cf : _cutflows->cfs) cf.fill(step, weight);
        }

        void record_final(const std::string& name, double weight)
        {
          if (!cutflow_enabled()) return;
          auto& cf = (*_cutflows)[name];
          cf.fill(cf.cuts.size(), weight);
        }

        /// A sequence of successive requirements, starting at an explicit row.
        void record_cuts(const std::string& name, size_t first,
                         const std::vector<bool>& passed, double weight)
        {
          if (!cutflow_enabled()) return;
          auto& cf = (*_cutflows)[name];
          if (!first) throw std::invalid_argument("The initial row is recorded by Analysis");
          if (first > cf.counts.size() || passed.size() > cf.counts.size() - first)
            throw std::out_of_range("Too many cuts for " + name);
          for (size_t i = 0; i < passed.size() && passed[i]; ++i) cf.fill(first + i, weight);
        }

        /// Reset the analysis-specific variables.
        virtual void analysis_specific_reset() = 0;

        /// @name Collection functions
        ///@{
        /// Run the analysis.
        virtual void run(const HEPUtils::Event*) = 0;
        /// Add the given result to the internal results list.
        void add_result(const SignalRegionData& sr);
        /// Add histograms to the internal results list
        void add_histograms(const Histograms& h);
        /// Set the covariance matrix, expressing SR correlations
        void set_covariance(const Eigen::MatrixXd& srcov);
        /// A convenience function for setting the SR covariance from a nested vector/initialiser list
        void set_covariance(const std::vector<std::vector<double>>&);
        /// A convenience function for setting the path to the ATLAS FullLikes BKG Json file
        void set_bkgjson(const std::string& bkgpath);
        /// Gather together the info for likelihood calculation.
        virtual void collect_results() = 0;
        ///@}

        // Every analysis should store its histograms
        Histograms _histograms;

      private:

        friend class AnalysisContainer;
        void configure_cutflows(bool enabled);
        std::unique_ptr<Cutflows> _cutflows;
        double _luminosity;
        bool _luminosity_is_set;
        bool _is_scaled;
        bool _needs_collection;
        AnalysisData _results;
        std::string _analysis_name;
        std::string _detector_name;
        std::string _collider_name;

      protected:

        // A map of event counters for the number of accepted events for each signal region.
        // This varible is just a shorthand reference to the actual map living
        // in _results._counters. (The reference is initialized in the constructor.)
        std::map<str, EventCounter>& _counters;

    };


    /// For analysis factory function definition
    #define DEFINE_ANALYSIS_FACTORY(ANAME)                                     \
      Analysis* create_Analysis_ ## ANAME()                                    \
      {                                                                        \
        return new Analysis_ ## ANAME();                                       \
      }                                                                        \
      std::string getDetector_ ## ANAME()                                      \
      {                                                                        \
        return std::string(Analysis_ ## ANAME::detector);                      \
      }


  }
}
