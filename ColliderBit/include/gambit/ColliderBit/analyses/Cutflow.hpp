//   GAMBIT: Global and Modular BSM Inference Tool
//   *********************************************
///  \file
///
///  The Cutflow and Cutflows classes
///
///  *********************************************
///
///  Authors (add name and date if you modify):
///
///  \author Andy Buckley
///          (andy.buckley@cern.ch)
///
///  \author Tomas Gonzalo
///          (tomas.gonzalo@kit.edu)
///
///  *********************************************

#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <ostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "gambit/ColliderBit/Utils.hpp"

namespace Gambit
{
  class Options;

  namespace ColliderBit
  {
    using namespace std;

    /// Additive moments in the same weight convention as the physical counters.
    struct WeightedCount
    {
      std::uint64_t n = 0;
      double sumW = 0;
      double sumW2 = 0;

      void fill(double w)
      {
        ++n;
        sumW += w;
        sumW2 += w * w;
      }

      void reset() { *this = WeightedCount(); }

      void combine(const WeightedCount& other, double factor = 1.)
      {
        n += other.n;
        sumW += factor * other.sumW;
        sumW2 += factor * factor * other.sumW2;
      }
    };

    /// Row zero is the initial sample. Parent -1 means no incremental efficiency.
    struct Cutflow
    {
      std::string name;
      std::vector<std::string> cuts;
      std::vector<int> parents;
      std::vector<WeightedCount> counts;

      Cutflow(const std::string& path, const std::vector<std::string>& labels,
              const std::vector<int>& previous = std::vector<int>())
        : name(path), cuts(labels), parents(previous), counts(labels.size() + 1)
      {
        if (parents.empty())
          for (size_t i = 0; i < counts.size(); ++i) parents.push_back(static_cast<int>(i) - 1);
        validate();
      }

      void validate() const
      {
        if (name.empty() || cuts.empty() || counts.size() != cuts.size() + 1 || parents.size() != counts.size())
          throw std::invalid_argument("Invalid cutflow layout for " + name);
        for (size_t i = 0; i < parents.size(); ++i)
          if (parents[i] < -1 || parents[i] >= static_cast<int>(i))
            throw std::invalid_argument("Invalid parent row for " + name + " at " + std::to_string(i));
      }

      void fill(size_t step, double weight) { counts.at(step).fill(weight); }

      void reset() { for (auto& count : counts) count.reset(); }

      void combine(const Cutflow& other, double factor = 1.)
      {
        if (name != other.name || cuts != other.cuts || parents != other.parents
            || counts.size() != other.counts.size())
          throw std::invalid_argument("Inconsistent cutflow rows for " + name);
        for (size_t i = 0; i < counts.size(); ++i) counts[i].combine(other.counts[i], factor);
      }
    };

    struct Cutflows
    {
      std::vector<Cutflow> cfs;
      /// Set once at collider finalization. Never applied to the stored moments.
      double yield_factor = 0;

      void addCutflow(const std::string& name, const std::vector<std::string>& cuts,
                      const std::vector<int>& parents = std::vector<int>())
      {
        for (const auto& cf : cfs)
          if (cf.name == name) throw std::invalid_argument("Duplicate cutflow " + name);
        cfs.emplace_back(name, cuts, parents);
      }

      Cutflow& operator[](const std::string& name)
      {
        for (auto& cf : cfs) if (cf.name == name) return cf;
        throw std::out_of_range("Requested cutflow '" + name + "' does not exist.");
      }

      const Cutflow& operator[](const std::string& name) const
      {
        for (const auto& cf : cfs) if (cf.name == name) return cf;
        throw std::out_of_range("Requested cutflow '" + name + "' does not exist.");
      }

      void reset()
      {
        yield_factor = 0;
        for (auto& cf : cfs) cf.reset();
      }

      void combine(const Cutflows& other, double factor = 1.)
      {
        if (cfs.size() != other.cfs.size())
          throw std::invalid_argument("Inconsistent number of cutflows");
        for (size_t i = 0; i < cfs.size(); ++i) cfs[i].combine(other.cfs[i], factor);
      }
    };

    /// Presentation settings keyed by analysis, then path, with (cut, target) values.
    using CutflowReferences = std::map<std::string, std::map<std::string, std::pair<std::string, double>>>;

    struct AnalysisData;
    void validate_cutflow_references(const CutflowReferences&, const std::vector<AnalysisData*>&);
    bool cutflow_requested(const Options& options, bool fallback = false);
    CutflowReferences cutflow_references(const Options& options);

    inline const std::pair<std::string, double>* cutflow_reference(
      const CutflowReferences& refs, const std::string& analysis, const std::string& path)
    {
      auto a = refs.find(analysis);
      if (a == refs.end()) return nullptr;
      auto cf = a->second.find(path);
      return cf == a->second.end() ? nullptr : &cf->second;
    }

    /// Shared, read-only presentation for GAMBIT, CBS and JSON.
    struct CutflowRow
    {
      std::string label;
      double cumulative, incremental, yield, mc_error, reference;
    };

    std::vector<CutflowRow> cutflow_rows(const Cutflow&, double yield_factor,
                                        const std::pair<std::string, double>* reference);
    void print_cutflows(std::ostream&, const Cutflows&, const std::string& analysis,
                        const CutflowReferences&, bool show_yields);
  }
}
