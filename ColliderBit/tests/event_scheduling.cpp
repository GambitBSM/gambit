// Maintainer-run check for the OpenMP event loop. Link with MCLoopInfo and OpenMP.
#include "gambit/ColliderBit/MCLoopInfo.hpp"
#include <algorithm>
#include <limits>
#include <omp.h>
#include <stdexcept>
#include <vector>

using Gambit::ColliderBit::MCLoopInfo;

void require(bool ok)
{
  if (!ok) throw std::runtime_error("Unexpected event batch state");
}

template <typename F>
void require_failure(F operation)
{
  try { operation(); }
  catch (const std::runtime_error&) { return; }
  throw std::runtime_error("Invalid event batch was accepted");
}

int main()
{
  MCLoopInfo loop;
  std::string collider = "fixture";
  loop.maxFailedEvents[collider] = 1;
  loop.invalidate_failed_points[collider] = false;
  loop.analyses[collider] = {};
  loop.detector_analyses[collider] = {};
  loop.convergence_options[collider] = {};
  loop.event_count[collider] = 0;
  loop.set_current_collider(collider);
  auto& ids = loop.completed_event_ids[collider];
  const auto reset = [&]()
  {
    loop.reset_flags();
    loop.current_event_count() = 0;
    ids.clear();
  };

  // Include idle workers and a partial final batch. Check the reservations
  // independently of the completed IDs produced by the manager.
  for (int workers : {1, 2, 8})
  {
    reset();
    loop.store_event_ids = true;
    std::vector<unsigned int> observed;
    for (int size : {7, 7, 1})
    {
      std::vector<std::vector<unsigned int>> slots(workers);
      loop.begin_event_batch(size);
      #pragma omp parallel num_threads(workers)
      {
        auto& local = slots.at(omp_get_thread_num());
        while (const int id = loop.claim_event()) local.push_back(id);
      }
      for (const auto& slot : slots) observed.insert(observed.end(), slot.begin(), slot.end());
      require(!loop.finish_event_batch(false, true));
    }
    std::sort(observed.begin(), observed.end());
    require(loop.current_event_count() == 15 && ids.size() == 15 && ids == observed);
    for (unsigned int i = 0; i < ids.size(); ++i) require(ids[i] == i + 1);
  }

  // Workers already past reservation can all encounter EOF. Repeated reports
  // for the same ID must not roll back another worker's event.
  for (bool record : {false, true})
  {
    reset();
    loop.store_event_ids = record;
    loop.begin_event_batch(6);
    for (int i = 1; i <= 4; ++i) require(loop.claim_event() == i);
    #pragma omp parallel for num_threads(4)
    for (int i = 0; i < 4; ++i) loop.report_end_of_event_file(2 + i % 2);
    require(loop.claim_event() == 0);
    require(loop.finish_event_batch(true, false));
    require(loop.current_event_count() == 2);
    require(record ? ids == std::vector<unsigned int>({1, 4}) : ids.empty());
  }

  // CBS pre-counted input must never publish a partially processed batch.
  for (int failure = 0; failure < 4; ++failure)
  {
    reset();
    loop.begin_event_batch(2);
    require(loop.claim_event() == 1 && loop.claim_event() == 2);
    if (failure == 0) loop.report_end_of_event_file(2);
    if (failure == 1)
    {
      require(!loop.report_generation_failure(2));
      require(loop.report_generation_failure(2));
    }
    if (failure == 2) loop.cancel_event_batch();
    if (failure == 3) loop.reject_event(2);
    require_failure([&]() { loop.finish_event_batch(false, true); });
    require(ids.empty() && loop.current_event_count() == 0);
  }

  reset();
  loop.begin_event_batch(2);
  require(loop.claim_event() == 1 && loop.claim_event() == 2);
  loop.reject_event(1);
  require(!loop.finish_event_batch(false, false));
  loop.begin_event_batch(1);
  require(loop.claim_event() == 3);
  require(!loop.finish_event_batch(false, false));
  require(loop.current_event_count() == 2 && ids == std::vector<unsigned int>({2, 3}));
  require_failure([&]() { loop.begin_event_batch(std::numeric_limits<int>::max()); });

  reset();
  require_failure([&]() { loop.begin_event_batch(0); });
  loop.begin_event_batch(1);
  require_failure([&]() { loop.finish_event_batch(false, false); });
  reset();
  loop.begin_event_batch(3);
  require(loop.claim_event() == 1);
  loop.cancel_event_batch();
  require(loop.claim_event() == 0);
  require_failure([&]() { loop.finish_event_batch(false, true); });
  reset();
  loop.begin_event_batch(1);
  require(loop.claim_event() == 1);
  // The only event in the final batch can fail conversion. Its replacement
  // gets a new iteration ID and is the only event counted.
  loop.reject_event(1);
  require(!loop.finish_event_batch(false, false));
  require(loop.current_event_count() == 0 && ids.empty());
  loop.begin_event_batch(1);
  require(loop.claim_event() == 2);
  require(!loop.finish_event_batch(false, false));
  require(loop.current_event_count() == 1 && ids == std::vector<unsigned int>({2}));

  // Pythia retries within one reservation. The failure budget is shared by
  // the workers of one collider and resets at the next collider.
  reset();
  loop.begin_event_batch(3);
  require(loop.claim_event() == 1 && loop.claim_event() == 2);
  int stopped = 0;
  #pragma omp parallel for num_threads(2) reduction(+:stopped)
  for (int id = 1; id <= 2; ++id)
    if (loop.report_generation_failure(id)) ++stopped;
  require(stopped == 1 && loop.claim_event() == 0);
  require(loop.finish_event_batch(true, false));
  require(loop.current_event_count() == 1 && ids.size() == 1);
  reset();
  loop.begin_event_batch(1);
  require(loop.claim_event() == 1 && !loop.report_generation_failure(1));
  require(!loop.finish_event_batch(false, false));
  require(loop.current_event_count() == 1);
  reset();
  loop.current_maxFailedEvents() = 0;
  loop.begin_event_batch(1);
  require(loop.claim_event() == 1 && loop.report_generation_failure(1));
  require(loop.finish_event_batch(true, false));
  require(loop.current_event_count() == 0 && ids.empty());
}
