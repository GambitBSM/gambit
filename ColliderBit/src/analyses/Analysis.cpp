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
///  \date 2023 Aug
///
///  \author Pengxuan Zhu
///  \date 2026 Oct
///
///  *********************************************

#include <vector>
#include "HEPUtils/Event.h"
#include "gambit/ColliderBit/analyses/Analysis.hpp"
#include "gambit/Utils/yaml_options.hpp"
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace Gambit
{
  namespace ColliderBit
  {

    bool cutflow_requested(const Options& options, bool fallback)
    {
      const bool display = options.getValueOrDef<bool>(false, "print_cutflows");
      const bool enabled = options.getValueOrDef<bool>(display || fallback, "check_cutflow");
      if (display && !enabled)
        throw std::invalid_argument("print_cutflows requires check_cutflow");
#ifndef CHECK_CUTFLOW
      if (enabled)
        throw std::invalid_argument("check_cutflow requires a build with -DCUTFLOW=ON");
#endif
      return enabled;
    }

    CutflowReferences cutflow_references(const Options& options)
    {
      CutflowReferences result;
      if (!options.hasKey("cutflow_references")) return result;
      const auto refs = options.getValue<YAML::Node>("cutflow_references");
      if (!refs.IsMap()) throw std::invalid_argument("cutflow_references must be a map");
      for (const auto& analysis : refs)
      {
        const auto name = analysis.first.as<std::string>();
        if (!analysis.second.IsMap())
          throw std::invalid_argument("Expected cutflow paths for " + name);
        for (const auto& entry : analysis.second)
        {
          const auto path = entry.first.as<std::string>();
          const auto label = entry.second["cut"].as<std::string>();
          const auto target = entry.second["target"].as<double>();
          if (label.empty() || !std::isfinite(target) || target < 0
              || !result[name].emplace(path, std::make_pair(label, target)).second)
            throw std::invalid_argument("Invalid cutflow reference for " + name + "/" + path);
        }
      }
      return result;
    }

    static size_t reference_index(const Cutflow& cf, const std::string& label)
    {
      const auto it = std::find(cf.cuts.begin(), cf.cuts.end(), label);
      if (label == "initial" && it == cf.cuts.end()) return 0;
      if (label == "initial" || it == cf.cuts.end() || std::find(it + 1, cf.cuts.end(), label) != cf.cuts.end())
        throw std::invalid_argument("Unknown or ambiguous reference cut " + cf.name + "/" + label);
      return 1 + (it - cf.cuts.begin());
    }

    void validate_cutflow_references(const CutflowReferences& refs, const std::vector<AnalysisData*>& analyses)
    {
      for (const auto& entry : refs)
      {
        const auto analysis = std::find_if(analyses.begin(), analyses.end(), [&](const AnalysisData* data)
        {
          return data->analysis_name == entry.first;
        });
        if (analysis == analyses.end() || !(*analysis)->cutflows)
          throw std::invalid_argument("No cutflows available for " + entry.first);
        const auto& flows = *(*analysis)->cutflows;
        for (const auto& path : entry.second)
          reference_index(flows[path.first], path.second.first);
      }
    }

    std::vector<CutflowRow> cutflow_rows(const Cutflow& cf, double factor,
                                         const std::pair<std::string, double>* reference)
    {
      const double missing = std::numeric_limits<double>::quiet_NaN();
      const auto ratio = [missing](double value, double total)
      {
        return total != 0 && std::isfinite(total) && std::isfinite(value / total) ? value / total : missing;
      };
      double ref_factor = missing;
      if (reference)
        ref_factor = ratio(reference->second, cf.counts.at(reference_index(cf, reference->first)).sumW);
      std::vector<CutflowRow> rows;
      for (size_t i = 0; i < cf.counts.size(); ++i)
      {
        const auto& c = cf.counts[i];
        const int parent = cf.parents[i];
        rows.push_back({i ? cf.cuts[i - 1] : "initial", ratio(c.sumW, cf.counts.front().sumW),
                        parent < 0 ? missing : ratio(c.sumW, cf.counts.at(parent).sumW),
                        factor * c.sumW, std::abs(factor) * std::sqrt(c.sumW2), ref_factor * c.sumW});
      }
      return rows;
    }

    void print_cutflows(std::ostream& output, const Cutflows& flows, const std::string& analysis,
                        const CutflowReferences& references, bool show_yields)
    {
      std::ostringstream table;
      const auto field = [&](double value)
      {
        table << std::setw(14);
        if (std::isfinite(value)) table << value;
        else table << "-";
      };
      for (const auto& cf : flows.cfs)
      {
        const auto* ref = cutflow_reference(references, analysis, cf.name);
        const auto rows = cutflow_rows(cf, flows.yield_factor, ref);
        size_t width = 8;
        for (const auto& row : rows) width = std::max(width, row.label.size() + 1);
        table << "  Cutflow: " << cf.name;
        if (ref) table << "  [" << ref->first << " = " << ref->second << "]";
        table << "\n  " << std::left << std::setw(width) << "Cut" << std::right << std::setw(12) << "N";
        for (const auto label : {"SumW", "SumW2", "A_cumu", "A_incr"}) table << std::setw(14) << label;
        if (show_yields) table << std::setw(14) << "Yield" << std::setw(14) << "MC stat";
        if (ref) table << std::setw(14) << "Reference";
        table << '\n';
        for (size_t i = 0; i < rows.size(); ++i)
        {
          const auto& row = rows[i];
          table << "  " << std::left << std::setw(width) << row.label << std::right << std::setw(12) << cf.counts[i].n;
          field(cf.counts[i].sumW);
          field(cf.counts[i].sumW2);
          field(row.cumulative);
          field(row.incremental);
          if (show_yields) { field(row.yield); field(row.mc_error); }
          if (ref) field(row.reference);
          table << '\n';
        }
      }
      output << table.str();
    }

    Analysis::Analysis() : _luminosity(0), _luminosity_is_set(false), _is_scaled(false), _needs_collection(true), _collider_name(""), _counters(_results._counters) {}

    /// Public method to reset this instance for reuse, avoiding the need for "new" or "delete".
    void Analysis::reset()
    {
      _is_scaled = false;
      _needs_collection = true;
      _results.clear();
      for (auto& counter : _counters) counter.second.reset();
      if (_cutflows) _cutflows->reset();
      _histograms = Histograms();
      analysis_specific_reset();
    }

    /// Analyze the event (accessed by reference).
    void Analysis::analyze(const HEPUtils::Event& e) { analyze(&e); }

    /// Analyze the event (accessed by pointer).
    void Analysis::analyze(const HEPUtils::Event* e)
    {
      _needs_collection = true;
      try
      {
        // Count the input once, including events rejected by an early return.
        if (cutflow_enabled())
        {
          const double weight = e->weight();
          for (auto& cf : _cutflows->cfs) cf.fill(0, weight);
        }
        run(e);
      }
      catch (const std::out_of_range& error)
      {
        throw std::out_of_range("ColliderBit analysis '" + _analysis_name
          + "', event " + std::to_string(e->id()) + ": " + error.what());
      }
      catch (int code)
      {
        throw std::runtime_error("ColliderBit analysis '" + _analysis_name
          + "', event " + std::to_string(e->id())
          + ": uncaught integer exception " + std::to_string(code));
      }
      // log_progress(); // Add this line to log progress after processing the event
    }

    /// Return the integrated luminosity.
    double Analysis::luminosity() const { return _luminosity; }

    /// Set the integrated luminosity.
    void Analysis::set_luminosity(double lumi)
    {
      _luminosity_is_set = true;
      _luminosity = lumi;
      _results.luminosity = lumi;
    }

    /// Set the analysis name
    void Analysis::set_analysis_name(str aname)
    {
      _analysis_name = aname;
      _results.analysis_name = _analysis_name;
    }

    /// Get the analysis name
    str Analysis::analysis_name() { return _analysis_name; }

    /// Set the detector name
    void Analysis::set_detector_name(str detname)
    {
      _detector_name = detname;
      _results.detector_name = _detector_name;
    }

    /// Get the detector name
    str Analysis::detector_name() { return _detector_name; }

    /// Set the collider name
    void Analysis::set_collider_name(str collname)
    {
      _collider_name = collname;
      _results.collider_name = _collider_name;
    }

    /// Get the collider name
    str Analysis::collider_name() { return _collider_name; }

    /// Get the collection of SignalRegionData for likelihood computation.
    const AnalysisData& Analysis::get_results()
    {
      if (_needs_collection)
      {
        collect_results();
        _needs_collection = false;
      }

      return _results;
    }

    /// An overload of get_results() with some additional consistency checks.
    const AnalysisData& Analysis::get_results(str& warning)
    {
      warning = "";
      if (not _luminosity_is_set) warning += "Luminosity has not been set for analysis " + _analysis_name + ".";
      if (not _is_scaled) warning += "Results have not been scaled for analysis " + _analysis_name + ".";

      return get_results();
    }

    /// Get a (non-const!) pointer to _results.
    AnalysisData* Analysis::get_results_ptr()
    {
      // Call get_results() to make sure everything has been collected properly, but ignore the return value
      get_results();
      // Now provide pointer to _results directly
      return &_results;
    }

    /// An overload of get_results_ptr() with some additional consistency checks.
    AnalysisData* Analysis::get_results_ptr(str& warning)
    {
      // Call get_results() to make sure everything has been collected properly, but ignore the return value
      get_results(warning);
      // Now provide pointer to _results directly
      return &_results;
    }

    /// Add the given result to the internal results list.
    void Analysis::add_result(const SignalRegionData& sr) { _results.add(sr); }

    void Analysis::configure_cutflows(bool enabled)
    {
#ifdef CHECK_CUTFLOW
      if (enabled && !_cutflows)
      {
        _cutflows.reset(new Cutflows);
        book_diagnostics();
        if (_cutflows->cfs.empty()) _cutflows.reset();
      }
      if (!enabled) _cutflows.reset();
#else
      (void)enabled;
#endif
    }

    /// Get the histograms
    const Histograms& Analysis::get_histograms() { return _results.histograms; }

    /// Add histograms to the internal results list
    void Analysis::add_histograms(const Histograms& h) { _results.add_histograms(h); }

    /// Set the path to the FullLikes BKG file
    void Analysis::set_bkgjson(const std::string& bkgpath) { _results.bkgjson_path = bkgpath; }

    /// Set the covariance matrix, expressing SR correlations
    void Analysis::set_covariance(const Eigen::MatrixXd& srcov) { _results.srcov = srcov; }

    /// A convenience function for setting the SR covariance from a nested vector/initialiser list
    void Analysis::set_covariance(const std::vector<std::vector<double>>& srcov)
    {
      Eigen::MatrixXd cov(srcov.size(), srcov.front().size());
      for (size_t i = 0; i < srcov.size(); ++i)
      {
        for (size_t j = 0; j < srcov.front().size(); ++j) { cov(i, j) = srcov[i][j]; }
      }
      set_covariance(cov);
    }

    /// Scale by xsec per event.
    void Analysis::scale(double xsec_per_event)
    {
      double factor = luminosity() * xsec_per_event;
      assert(factor >= 0);
      for (SignalRegionData& sr : _results) { sr.scale_signal(factor); }
      if (_cutflows)
      {
        _cutflows->yield_factor = factor;
        _results.cutflows = std::make_shared<const Cutflows>(*_cutflows);
      }
      _results.histograms.scale(factor);
      _is_scaled = true;
    }

    /// Add the results of another analysis to this one. Argument is not const, because the other needs to be able to gather its results if necessary.
    void Analysis::add(Analysis* other)
    {
      if (_needs_collection || _results.empty())
      {
        collect_results();
        _needs_collection = false;
      }
      if (this == other)
      {
        return;
      }

      const AnalysisData& otherResults = other->get_results();
      /// @todo Access by name, including merging disjoint region sets?
      assert(otherResults.size() == _results.size());

      for (size_t i = 0; i < _results.size(); ++i) { _results[i].combine_SR_MC_signal(otherResults[i]); }
      for (auto& pair : _counters) { pair.second += other->_counters.at(pair.first); }

      if (bool(_cutflows) != bool(other->_cutflows))
        throw std::logic_error("Inconsistent cutflow configuration for " + _analysis_name);
      if (_cutflows) _cutflows->combine(*other->_cutflows);
      _results.histograms.combine(otherResults.histograms);
      _needs_collection = false;
    }

    /// Set the store_accepted_event_IDs bool for the EventCounter instances in this analysis
    void Analysis::set_store_accepted_event_IDs(bool setting)
    {
      for (auto& histogram : _histograms.histos1d)
        histogram.store_accepted_event_ids = setting;
      for (auto& kv : _counters)
      {
        // kv.first (key) is the SR name
        // kv.second (value) is the EventCounter instance
        kv.second.set_store_accepted_event_IDs(setting);
      }
    }


  }
}
