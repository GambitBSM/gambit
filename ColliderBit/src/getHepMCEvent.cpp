//   GAMBIT: Global and Modular BSM Inference Tool
//   *********************************************
///  \file
///
///  HepMC event file reader module function
///
///  *********************************************
///
///  Authors (add name and date if you modify):
///
///  \author Andy Buckley
///          (andy.buckley@cern.ch)
///  \date 2019 June
///
///  \author Pat Scott
///          (p.scott@imperial.ac.uk)
///  \date 2019 June
///
///  \author Anders Kvellestad
///          (a.kvellestad@imperial.ac.uk)
///  \date 2019 June
///
///  \author Tomas Gonzalo
///          (tomas.gonzalo@monash.edu)
///  \date 2019 Sep, Oct
///  \date 2020 Apr
///
///  \author Tomek Procter
///           (t.procter.1@research.gla.ac.uk)
///  \date 2019 October
///  \date 2021 November
///
///  \author Yang Zhang
///           (tsp116@ic.ac.uk)
///  \date 2020 June
///
///  \author Pengxuan Zhu
///  \date 2026 Oct
///
///  *********************************************

#include "gambit/cmake/cmake_variables.hpp"

#ifndef EXCLUDE_HEPMC

#include "gambit/ColliderBit/ColliderBit_eventloop.hpp"
#include "gambit/Utils/util_functions.hpp"
#include "gambit/Utils/yaml_options.hpp"
#include "gambit/ColliderBit/HepMCReader.hpp"
#include "gambit/ColliderBit/colliders/Pythia8/Py8EventConversions.hpp"
#include "HepMC3/GenEvent.h"
#include "HepMC3/GenParticle.h"
#include "HepMC3/GenRunInfo.h"
#include "HepMC3/GenCrossSection.h"

#include <cmath>
#include <exception>
#include <sstream>
#include <utility>
#include <vector>

#define DEBUG_PREFIX "DEBUG: OMP thread " << omp_get_thread_num() << ":  "
//#define COLLIDERBIT_DEBUG

namespace Gambit
{

  namespace ColliderBit
  {

    namespace
    {
      struct CBSBeamInfo
      {
        int pid_1 = 0;
        int pid_2 = 0;
        double energy_1_GeV = 0.0;
        double energy_2_GeV = 0.0;
        double collision_energy_TeV = 0.0;
      };

      std::pair<HepMC3::ConstGenParticlePtr, HepMC3::ConstGenParticlePtr>
      get_cbs_beam_particles(const HepMC3::GenEvent& event)
      {
        const std::vector<HepMC3::ConstGenParticlePtr> beams = event.beams();
        if (beams.size() >= 2 && beams[0] && beams[1])
        {
          return std::make_pair(beams[0], beams[1]);
        }

        std::vector<HepMC3::ConstGenParticlePtr> status_four_beams;
        for (const HepMC3::ConstGenParticlePtr& particle : event.particles())
        {
          if (particle && particle->status() == 4) status_four_beams.push_back(particle);
        }
        if (status_four_beams.size() >= 2)
        {
          return std::make_pair(status_four_beams[0], status_four_beams[1]);
        }

        throw std::runtime_error(
          "CBS HepMC run validation could not identify two beam particles."
        );
      }

      CBSBeamInfo inspect_cbs_beam_info(const HepMC3::GenEvent& event)
      {
        const std::pair<HepMC3::ConstGenParticlePtr, HepMC3::ConstGenParticlePtr> beams =
          get_cbs_beam_particles(event);
        const HepMC3::FourVector beam_sum = beams.first->momentum() + beams.second->momentum();
        const double s_GeV2 = beam_sum.m2();
        if (!std::isfinite(s_GeV2) || s_GeV2 <= 0.0)
        {
          throw std::runtime_error(
            "CBS HepMC run validation found a non-positive beam invariant mass squared."
          );
        }

        CBSBeamInfo result;
        result.pid_1 = beams.first->pid();
        result.pid_2 = beams.second->pid();
        result.energy_1_GeV = beams.first->momentum().e();
        result.energy_2_GeV = beams.second->momentum().e();
        result.collision_energy_TeV = std::sqrt(s_GeV2) / 1000.0;
        if (!std::isfinite(result.energy_1_GeV)
            || !std::isfinite(result.energy_2_GeV)
            || !std::isfinite(result.collision_energy_TeV)
            || result.energy_1_GeV <= 0.0
            || result.energy_2_GeV <= 0.0
            || result.collision_energy_TeV <= 0.0)
        {
          throw std::runtime_error("CBS HepMC run validation found invalid beam information.");
        }
        return result;
      }

      bool cbs_beam_energy_match(double lhs_GeV, double rhs_GeV,
                                 double absolute_tolerance_GeV,
                                 double relative_tolerance)
      {
        const double difference = std::abs(lhs_GeV - rhs_GeV);
        const double average = (std::abs(lhs_GeV) + std::abs(rhs_GeV)) / 2.0;
        return difference <= absolute_tolerance_GeV
               || difference <= relative_tolerance * average;
      }

      bool cbs_collision_energy_match(double lhs_TeV, double rhs_TeV,
                                      double tolerance_TeV)
      {
        return std::abs(lhs_TeV - rhs_TeV) <= tolerance_TeV;
      }

      void validate_cbs_event(const HepMC3::GenEvent& event, const Options& options)
      {
        if (!options.getValueOrDef<bool>(false, "cbs_check_hepmc_run")) return;

        const std::vector<int> reference_ids =
          options.getValueOrDef<std::vector<int>>({}, "cbs_reference_beam_ids");
        const std::vector<double> reference_energies =
          options.getValueOrDef<std::vector<double>>({}, "cbs_reference_beam_energies_GeV");
        if (reference_ids.size() != 2 || reference_energies.size() != 2)
        {
          throw std::runtime_error(
            "CBS HepMC run validation has incomplete first-event beam information."
          );
        }

        const CBSBeamInfo current = inspect_cbs_beam_info(event);
        const double collision_tolerance_TeV =
          options.getValueOrDef<double>(0.001, "cbs_collision_energy_tolerance_TeV");
        const double beam_absolute_tolerance_GeV =
          options.getValueOrDef<double>(1.0, "cbs_beam_energy_tolerance_GeV");
        const double beam_relative_tolerance =
          options.getValueOrDef<double>(1.0e-3, "cbs_beam_energy_relative_tolerance");
        const int reference_pid_1 = reference_ids[0];
        const int reference_pid_2 = reference_ids[1];
        const double reference_energy_1 = reference_energies[0];
        const double reference_energy_2 = reference_energies[1];
        const double reference_collision_energy =
          options.getValueOrDef<double>(0.0, "cbs_reference_collision_energy_TeV");

        const bool direct = current.pid_1 == reference_pid_1 && current.pid_2 == reference_pid_2
          && cbs_beam_energy_match(current.energy_1_GeV, reference_energy_1, beam_absolute_tolerance_GeV, beam_relative_tolerance)
          && cbs_beam_energy_match(current.energy_2_GeV, reference_energy_2, beam_absolute_tolerance_GeV, beam_relative_tolerance);
        const bool swapped = current.pid_1 == reference_pid_2 && current.pid_2 == reference_pid_1
          && cbs_beam_energy_match(current.energy_1_GeV, reference_energy_2, beam_absolute_tolerance_GeV, beam_relative_tolerance)
          && cbs_beam_energy_match(current.energy_2_GeV, reference_energy_1, beam_absolute_tolerance_GeV, beam_relative_tolerance);
        const bool collision_energy_match = cbs_collision_energy_match(
          current.collision_energy_TeV, reference_collision_energy,
          collision_tolerance_TeV);

        if (!(direct || swapped) || !collision_energy_match)
        {
          std::ostringstream message;
          message << "CBS HepMC run conditions changed after the first event: current beams ("
                  << current.pid_1 << ", " << current.pid_2 << ") at "
                  << current.energy_1_GeV << ", " << current.energy_2_GeV
                  << " GeV, sqrt(s) = " << current.collision_energy_TeV
                  << " TeV; expected beams (" << reference_pid_1 << ", "
                  << reference_pid_2 << ") at " << reference_energy_1 << ", "
                  << reference_energy_2 << " GeV, sqrt(s) = "
                  << reference_collision_energy << " TeV.";
          throw std::runtime_error(message.str());
        }
      }
    }

    /// A nested function that reads in HepMC event files
    void readHepMCEvent(HepMC3::GenEvent& result, const str HepMC_filename,
                        const MCLoopInfo& RunMC, const int iteration,
                        void(*halt)(), const Options* input_options = nullptr)
    {
      result.clear();

      static std::unique_ptr<HepMC3::Reader> reader;
      static YAML::Node files;
      static std::size_t file_index;
      static long long file_events;
      static std::shared_ptr<HepMC3::GenRunInfo> logical_run;
      static bool normalised;
      static bool stream_stopped;
      if (iteration == BASE_INIT)
      {
        normalised = input_options && input_options->hasKey("cbs_inputs");
        stream_stopped = false;
        file_index = 0;
        file_events = 0;
        RunMC.input_file_statistics.clear();
        RunMC.input_event_sources.clear();
        files = normalised ? YAML::Clone(input_options->getValue<YAML::Node>("cbs_inputs")) : YAML::Node();
        reader = make_hepmc_reader(normalised ? files[0]["file"].as<str>() : HepMC_filename);
        logical_run = std::make_shared<HepMC3::GenRunInfo>();
        logical_run->set_weight_names({"nominal"});
      }
      if (iteration == BASE_FINALIZE) { reader.reset(); logical_run.reset(); }
      if (iteration < 0) return;

      bool event_retrieved = false;
      std::exception_ptr input_error;
      #pragma omp critical (reading_HepMCEvent)
      {
        try
        {
          // A worker already waiting here must not reuse a failed reader.
          while (!stream_stopped)
          {
            result.clear();
            event_retrieved = reader->read_event(result) && !result.particles().empty();
            if (event_retrieved) break;
            if (!normalised) break;
            const auto expected = files[file_index]["n_events"].as<long long>();
            if (file_events != expected)
              throw std::runtime_error("HepMC input changed or failed during analysis: "
                                       + files[file_index]["file"].as<str>());
            if (file_index + 1 >= files.size())
              throw std::runtime_error("Unexpected end of normalised HepMC input stream.");
            ++file_index;
            file_events = 0;
            reader = make_hepmc_reader(files[file_index]["file"].as<str>());
          }
          if (!event_retrieved)
          {
            stream_stopped = true;
            RunMC.report_end_of_event_file(iteration);
          }
          if (event_retrieved && input_options)
          {
            if (input_options->getValueOrDef<bool>(false, "cbs_normalize_hepmc_units"))
              result.set_units(HepMC3::Units::GEV, HepMC3::Units::MM);
            validate_cbs_event(result, *input_options);
          }
          if (event_retrieved && normalised)
          {
            const str filename = files[file_index]["file"].as<str>();
            const str nominal = input_options->getValueOrDef<str>("", "nominal_weight_name");
            const double raw = nominal_hepmc_weight(result, nominal, filename);
            auto& statistics = RunMC.input_file_statistics[filename];
            ++statistics.n_events;
            ++file_events;
            if (file_events > files[file_index]["n_events"].as<long long>())
              throw std::runtime_error("HepMC input gained events after validation: " + filename);
            statistics.sum_weights += raw;
            statistics.sum_weights2 += raw * raw;
            if (input_options->getValueOrDef<bool>(false, "trace_input_events"))
              RunMC.input_event_sources.push_back({iteration, filename, file_events, result.event_number()});
            // These are independent LO events in a single physical mixture.
            // Uniform run metadata and cross section make source-file boundaries
            // invisible to the analyses: no shared handler is reset or mutated.
            result.set_run_info(logical_run);
            result.weights() = {raw * files[file_index]["weight_scale"].as<double>()};
            result.set_event_number(iteration);
            auto cross_section = std::make_shared<HepMC3::GenCrossSection>();
            cross_section->set_cross_section(input_options->getValue<double>("cbs_cross_section_pb"),
                                            input_options->getValue<double>("cbs_cross_section_uncert_pb"));
            result.set_cross_section(cross_section);
          }
        }
        catch (...)
        {
          stream_stopped = true;
          RunMC.cancel_event_batch();
          input_error = std::current_exception();
        }
      }
      // Rethrow on the same worker, outside the OpenMP critical region.
      if (input_error) std::rethrow_exception(input_error);
      if (!event_retrieved) halt();

   }
    /// A nested function that reads in HepMC event files
    void getHepMCEvent(HepMC3::GenEvent& result)
    {
      using namespace Pipes::getHepMCEvent;

      // Get yaml options
      const static str HepMC_filename = runOptions->getValueOrDef<str>("", "hepmc_filename");

      // Get the HepMC event
      readHepMCEvent(result, HepMC_filename, *Dep::RunMC, *Loop::iteration, Loop::halt, &*runOptions);
    }

    /// A nested function that reads in HepMC event files and converts them to HEPUtils::Event format
    void getHepMCEvent_HEPUtils(HEPUtils::Event &result)
    {
      using namespace Pipes::getHepMCEvent_HEPUtils;

      // Get yaml options
      const static str HepMC_filename = runOptions->getValueOrDef<str>("", "hepmc_filename");
      const static double jet_pt_min = runOptions->getValueOrDef<double>(10.0, "jet_pt_min");
      const parsed_jet_collection_settings parsed_collections = read_jet_collection_settings_from_options(*runOptions);
      const std::vector<jet_collection_settings>& all_jet_collection_settings = parsed_collections.collections;
      const str& jetcollection_taus = parsed_collections.jetcollection_taus;

      // Get the HepMC event
      //HepMC3::GenEvent ge = *Dep::HardScatteringEvent;
      HepMC3::GenEvent ge;
      readHepMCEvent(ge, HepMC_filename, *Dep::RunMC, *Loop::iteration, Loop::halt);

      //We need to not do anything else on special iterations, where an event has not actually been extracted:
      if (*Loop::iteration < 0) return;

      //Translate to HEPUtils event by calling the unified HEPMC/Pythia event converter:
      Gambit::ColliderBit::convertParticleEvent(ge.particles(), result, all_jet_collection_settings, jetcollection_taus, jet_pt_min);
      // The converter clears its destination, including weights and event ID.
      result.set_weight(ge.weights().empty() ? 1.0 : ge.weight());
      result.set_id(*Loop::iteration);

    }

    void convertHepMCEvent_HEPUtils(HEPUtils::Event &result)
    {
      using namespace Pipes::convertHepMCEvent_HEPUtils;

      //Don't do anything on special iterations: you'll just end up dereferencing a nullptr
      if (*Loop::iteration < 0) return;

      //HepMC Event should just be sitting waiting for us.
      HepMC3::GenEvent ge = *Dep::HardScatteringEvent;

      //Get yaml options required for conversion
      const static double jet_pt_min = runOptions->getValueOrDef<double>(10.0, "jet_pt_min");
      const parsed_jet_collection_settings parsed_collections = read_jet_collection_settings_from_options(*runOptions);
      const std::vector<jet_collection_settings>& all_jet_collection_settings = parsed_collections.collections;
      const str& jetcollection_taus = parsed_collections.jetcollection_taus;

      //Translate to HEPUtils event by calling the unified HEPMC/Pythia event converter:
      Gambit::ColliderBit::convertParticleEvent(ge.particles(), result, all_jet_collection_settings, jetcollection_taus, jet_pt_min);
      // The converter clears its destination, including weights and event ID.
      result.set_weight(ge.weights().empty() ? 1.0 : ge.weight());
      result.set_id(*Loop::iteration);
    }

  }
}

#endif
