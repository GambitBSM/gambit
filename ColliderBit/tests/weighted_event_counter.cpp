// Maintainer-run unit check. This file is not part of the production analysis catalogue.
#include "gambit/ColliderBit/MC_convergence.hpp"
#include "gambit/ColliderBit/analyses/SignalRegionData.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

using namespace Gambit::ColliderBit;

void close(double actual, double expected)
{
  if (!std::isfinite(actual) || std::abs(actual - expected) > 1e-12 * std::max(1.0, std::abs(expected)))
    throw std::runtime_error("Weighted EventCounter/SignalRegionData mismatch");
}

int main()
{
  HEPUtils::Event event;
  EventCounter first("SR"), second("SR");
  first.set_store_accepted_event_IDs(true);
  second.set_store_accepted_event_IDs(true);
  event.set_id(1); event.set_weight(0.5); first.add_event(event);
  event.set_id(2); event.set_weight(3.0); second.add_event(event);
  first.combine(second); // Independent thread/file accumulators.
  close(first.weight_sum(), 3.5);
  close(first.weight_sum2(), 9.25);
  SignalRegionData sr(first, 0, {0, 0});
  close(sr.n_sig_MC_stat, std::sqrt(9.25));
  close(sr.n_sig_MC_sys, 0);
  // Total input weights [0.5, 1, 3], selected [0.5, 3], L=10/fb, sigma=2 fb.
  sr.n_sig_scaled = 20.0 * 3.5 / 4.5;
  close(sr.calc_n_sig_scaled_err(), 20.0 * std::sqrt(9.25) / 4.5);
  if (sr.accepted_event_ids != std::vector<unsigned int>({1, 2}))
    throw std::runtime_error("Event provenance was lost during merge");
  EventCounter scaled("SR");
  scaled.add_event(event, 8.5, 0.2);
  SignalRegionData with_systematic(scaled, 0, {0, 0});
  close(with_systematic.n_sig_MC_stat, 8.5);
  close(with_systematic.n_sig_MC_sys, 0.2);
  EventCounter added("SR"); added += first;
  close(added.weight_sum2(), 9.25);
  first.reset(); close(first.weight_sum2(), 0); close(first.weight_sum(), 0);
  first.init("new"); close(first.weight_sum2(), 0);

  // A fixed efficiency changes the yield but leaves the relative MC error unchanged.
  convergence_settings settings{0.11, false, true, true};
  for (double weight : {1.0, 0.65, 2.0})
  {
    EventCounter counter("SR");
    for (int i = 0; i < 100; ++i) counter.add_event(event, weight);
    SignalRegionData weighted("alias", 0, counter, {0, 0});
    close(weighted.n_sig_MC_stat / weighted.n_sig_MC, 0.1);
    if (!settings.sr_converged(weighted.n_sig_MC, counter.weight_sum2(), 0.0))
      throw std::runtime_error("Uniform weight rescaling changed MC convergence");
  }

  // One event of weight 100 has the same yield as 100 unit events but 100% MC error.
  if (settings.sr_converged(100.0, 10000.0, 0.0))
    throw std::runtime_error("A single large weight passed the precision target");
  if (settings.sr_converged(1.0, std::numeric_limits<double>::infinity(), 0.0))
    throw std::runtime_error("Non-finite MC variance passed the precision target");
  settings.stop_at_sys = true;
  if (!settings.sr_converged(2.0, 4.0, 5.0) || settings.sr_converged(2.0, 4.0, 3.0))
    throw std::runtime_error("Systematic stopping used the wrong variance");

  // Opposite weights on separate workers cancel in the yield only.
  EventCounter positive("SR"), negative("SR");
  positive.add_event(event, 2.0, 0.3);
  negative.add_event(event, -2.0, 0.4);
  SignalRegionData combined(positive, 0, {0, 0});
  combined.combine_SR_MC_signal(SignalRegionData(negative, 0, {0, 0}));
  close(combined.n_sig_MC, 0.0);
  close(combined.n_sig_MC_stat, std::sqrt(8.0));
  close(combined.n_sig_MC_sys, 0.5);
  combined.scale_signal(3.0);
  close(combined.calc_n_sig_scaled_err(), 3.0 * std::sqrt(8.25));
  settings.target_stat = 1.0;
  if (!combined.has_signal() || settings.sr_converged(0.0, 8.0, 0.25)
      || !settings.sr_converged(0.0, 0.0, 0.0))
    throw std::runtime_error("A cancellation was confused with an empty SR");
}
