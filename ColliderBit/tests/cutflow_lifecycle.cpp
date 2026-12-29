// Maintainer-run regression test: link with the configured ColliderBit/Utils
// objects and dependencies. This is not a registered physics analysis.
#include "gambit/ColliderBit/analyses/Analysis.hpp"
#include "gambit/ColliderBit/analyses/AnalysisContainer.hpp"
#include "gambit/ColliderBit/analyses/AnalysisMacros.hpp"
#include <cmath>
#include <memory>
#include <stdexcept>

using namespace Gambit::ColliderBit;
using Gambit::str;

void require(bool condition, const char* message)
{
  if (!condition) throw std::runtime_error(message);
}

class CutflowProbe : public Analysis
{
public:
  CutflowProbe()
  {
    set_analysis_name("CutflowProbe");
    set_luminosity(1.);
    defineSignalRegion("SR");
  }

  bool legacy_integer = false;
  double unexpected_weight() const { throw std::logic_error("Disabled cutflow evaluated a weight"); }

private:
  void run(const HEPUtils::Event* event) override
  {
    if (legacy_integer) throw 23;
    // No path named SR exists. Signal counting must still work.
    FILL_SIGNAL_REGION("SR");
    RECORD_CUT("missing", 1, unexpected_weight());
  }

  void collect_results() override { add_result(SignalRegionData(_counters.at("SR"), 0, {0, 0})); }
  void analysis_specific_reset() override {}
};

void check_photon_variants()
{
  const std::vector<std::pair<str, std::size_t>> variants = {
    {"ATLAS_SUSY_2016_27", 7}, {"ATLAS_SUSY_2016_27_1Photon", 3}, {"ATLAS_SUSY_2016_27_2Photon", 4}
  };
  for (bool enabled : {false, true})
  {
    AnalysisContainer container;
    container.set_current_collider("LHC");
    container.init({variants[0].first, variants[1].first, variants[2].first});
    container.configure_cutflows(enabled);
    for (int point = 0; point < 2; ++point)
    {
      if (point) container.reset();
      for (const auto& variant : variants)
      {
        auto* analysis = container.get_current_analyses_map().at(variant.first);
        const auto& result = analysis->get_results();
        require(result.size() == variant.second, "Photon SR selection changed");
        require(!result.cutflows, "A convergence read published cutflows");
        analysis->scale(1.);
        require(bool(result.cutflows) == enabled, "Unexpected diagnostics state");
        if (!enabled) continue;
        const auto& cf = (*result.cutflows)[variant.first];
        require(result.cutflows->cfs.size() == 1 && cf.counts.size() == 52, "Photon booking changed");
        for (const auto& c : cf.counts) require(c.n == 0 && c.sumW2 == 0., "Stale photon moments");
      }
    }
  }
}

void check_workers()
{
  const str name = "CMS_SUS_19_006";
  AnalysisContainer first, second, idle;
  for (auto* worker : {&first, &second, &idle})
  {
    worker->set_current_collider("LHC");
    worker->init({name});
    worker->configure_cutflows(true);
  }

  // Empty jet collections fail before any stochastic detector decision.
  HEPUtils::Event event;
  event.set_weight(2.);
  first.analyze(event);
  auto* primary = first.get_current_analyses_map().at(name);
  require(!primary->get_results().cutflows && !primary->get_results().cutflows, "Early cutflow snapshot");
  event.set_weight(3.);
  second.analyze(event);
  first.collect_and_add_signal({&first, &second, &idle});
  first.scale(2.);
  const auto saved = primary->get_results().cutflows;
  const auto& initial = saved->cfs.at(0).counts.at(0);
  require(initial.n == 2 && initial.sumW == 5. && initial.sumW2 == 13., "Worker merge lost moments");
  require(saved->yield_factor == 2. * primary->luminosity(), "Wrong physical scale");
  first.reset();
  first.collect_and_add_signal({&first});
  first.scale(1.);
  require(primary->get_results().cutflows->cfs.at(0).counts.at(0).n == 0, "Stale point");
  require(initial.n == 2, "Reset changed a published snapshot");
}

void check_moments()
{
  Cutflow a("jets", {"selected", "A", "B"}, {-1, 0, 1, 1});
  Cutflow b = a, mixed = a;
  for (int i = 0; i < 2; ++i)
  {
    a.fill(0, 1.);
    b.fill(0, 1.);
    a.fill(1, 1.);
    a.fill(3, 1.);
  }
  mixed.combine(a, 0.5);
  mixed.combine(b, 1.5);
  auto rows = cutflow_rows(mixed, 10., nullptr);
  require(mixed.counts[1].n == 2 && mixed.counts[1].sumW2 == 0.5, "Invalid process weights");
  require(rows[1].yield == 10. && rows[1].cumulative == 0.25, "Wrong mixture yield or acceptance");
  require(rows[3].incremental == 1. && rows[3].mc_error == 10. * std::sqrt(0.5), "Wrong branch or error");

  b.parents[3] = 2;
  bool caught = false;
  try { mixed.combine(b); } catch (const std::invalid_argument&) { caught = true; }
  require(caught, "Mismatched branch layout accepted");
  b.parents[3] = 1;
  b.cuts[0] = "incompatible";
  caught = false;
  try { mixed.combine(b); } catch (const std::invalid_argument&) { caught = true; }
  require(caught, "Mismatched cut labels accepted");

  a.reset();
  a.fill(1, 100.);
  a.fill(2, 50.);
  a.fill(1, 300.);
  a.fill(2, 120.);
  const std::pair<str, double> ref{"selected", 1423.};
  for (int i = 0; i < 2; ++i)
  {
    const auto view = cutflow_rows(a, 3., &ref);
    require(std::abs(view[2].reference - 604.775) < 1e-10, "Wrong reference normalization");
    require(view[2].yield == 510. && a.counts[2].sumW == 170., "In-place normalization");
  }
  a.reset();
  for (double w : {1., -1., 0.}) a.fill(1, w);
  require(a.counts[1].n == 3 && a.counts[1].sumW2 == 2., "Cancellation lost statistics");
  require(std::isnan(cutflow_rows(a, 3., &ref)[2].reference), "Zero denominator reported as valid");
  a.reset();
  a.fill(1, 2. * 0.95);
  require(std::abs(a.counts[1].sumW2 - 3.61) < 1e-12, "Efficiency not squared");
}

int main()
{
  check_moments();
#ifdef CHECK_CUTFLOW
  check_photon_variants();
  check_workers();
#endif
  HEPUtils::Event event;
  event.set_id(17);
  event.set_weight(2.);
  CutflowProbe probe;
  probe.analyze(event);
  const auto& result = probe.get_results();
  require(!result.cutflows && result[0].n_sig_MC == 2. && result[0].n_sig_MC_stat == 2.,
          "Disabled cutflow changed physical counting");

  Cutflows empty;
  const Cutflows& constant = empty;
  bool caught = false;
  try { constant["unknown"]; } catch (const std::out_of_range&) { caught = true; }
  require(caught, "Const lookup did not throw a typed error");
  probe.legacy_integer = true;
  caught = false;
  try { probe.analyze(event); }
  catch (const std::runtime_error& error)
  {
    const std::string message = error.what();
    caught = message.find("CutflowProbe") != std::string::npos
          && message.find("17") != std::string::npos && message.find("23") != std::string::npos;
  }
  require(caught, "A legacy integer exception escaped without context");
}
