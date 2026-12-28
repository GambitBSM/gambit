//   GAMBIT: Global and Modular BSM Inference Tool
//   *********************************************
/// Shared accepted-event CSV export for ColliderBit and CBS.
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace Gambit
{
  namespace ColliderBit
  {
    struct AnalysisData;

    /// Incremental checksum for CBS checkpoint files and their settings.
    inline std::uint64_t fnv1a64(const std::string& text, std::uint64_t hash = 14695981039346656037ull)
    {
      for (unsigned char character : text)
      {
        hash ^= character;
        hash *= 1099511628211ull;
      }
      return hash;
    }

    inline std::string accepted_events_filename(const std::string& collider,
                                                const std::string& detector,
                                                const std::string& suffix = "")
    {
      return "accepted_events__" + collider + "__" + detector + suffix + ".csv";
    }

    inline std::string accepted_events_column(const std::string& analysis,
                                              const std::string& region,
                                              std::size_t index)
    {
      return analysis + "::" + region + "__i" + std::to_string(index);
    }

    /// CBS children write fresh files under their private prefix and return checksums.
    std::map<std::string, std::uint64_t> export_accepted_events(
      const std::vector<AnalysisData*>& analyses,
      const std::map<std::string, std::vector<unsigned int>>& completed_event_ids,
      const std::string& job_prefix);

    /// Append completed-event acceptance rows, grouped by collider and detector.
    /// Existing files must have the same SR columns in the same order.
    /// CSVs contain unweighted 0/1 acceptance; local event IDs are not exported.
    void export_accepted_events(
      const std::vector<AnalysisData*>& analyses,
      const std::map<std::string, std::vector<unsigned int>>& completed_event_ids);
  }
}
