//   GAMBIT: Global and Modular BSM Inference Tool
//   *********************************************
///  \file
///
///  SignalRegionData struct.
///
///  *********************************************
///
///  Authors (add name and date if you modify):
///
///  \author Abram Krislock
///          (a.m.b.krislock@fys.uio.no)
///
///  \author Andy Buckley
///          (andy.buckley@cern.ch)
///
///  \author Anders Kvellestad
///          (anders.kvellestad@fys.uio.no)
///  \date often
///
///  \author Pat Scott
///          (p.scott@imperial.ac.uk)
///  \date 2019 Feb
///
///  \author Pengxuan Zhu
///  \date 2026 Oct
///
///  *********************************************

#pragma once

#include "Eigen/Core"

#include <string>
#include <map>
#include <iostream>
#include <sstream>
#include <vector>
#include <cmath>
#include <cfloat>
#include <limits>
#include <memory>
#include <iomanip>
#include <algorithm>
#include "gambit/ColliderBit/analyses/EventCounter.hpp"

namespace Gambit
{
  namespace ColliderBit
  {

    /// A simple container for the result of one signal region from one analysis.
    struct SignalRegionData
    {

      /// Constructor with EventCounter arg for the signal count and SR name
      SignalRegionData(const EventCounter& scounter,
                       double nobs, const std::pair<double,double>& nbkg,
                       double nsigscaled=0)
       : SignalRegionData(scounter.name(), nobs, scounter, nbkg, nsigscaled)
      {}

      /// Constructor with EventCounter arg for the signal count, but separate name
      SignalRegionData(const std::string& sr,
                       double nobs, const EventCounter& scounter, const std::pair<double,double>& nbkg,
                       double nsigscaled=0)
       : SignalRegionData(sr, nobs, scounter.weight_sum(), nbkg.first, scounter.weight_sum_err(),
                          nbkg.second, nsigscaled, scounter.weight_sum2())
      {
        accepted_event_ids = scounter.get_event_acceptance_record();
        has_event_records = scounter.store_accepted_event_IDs();
      }

      /// Constructor with {n,nsys} pair args
      SignalRegionData(const std::string& sr,
                       double nobs, const std::pair<double,double>& nsigMC, const std::pair<double,double>& nbkg,
                       double nsigscaled=0)
       : SignalRegionData(sr, nobs, nsigMC.first, nbkg.first, nsigMC.second, nbkg.second, nsigscaled)
      {}

      /// A count supplied without a variance uses the unit-weight Poisson convention.
      SignalRegionData(const std::string& sr,
                       double nobs, double nsigMC, double nbkg,
                       double nsigMCsys, double nbkgerr, double nsigscaled=0)
       : SignalRegionData(sr, nobs, nsigMC, nbkg, nsigMCsys, nbkgerr, nsigscaled, nsigMC)
      {}

      /// For independent weighted events the MC variance is the sum of squared weights.
      SignalRegionData(const std::string& sr,
                       double nobs, double nsigMC, double nbkg,
                       double nsigMCsys, double nbkgerr, double nsigscaled, double sumw2) :
        sr_label(sr),
        n_obs(nobs),
        n_sig_MC(nsigMC),
        n_sig_MC_sys(nsigMCsys),
        n_sig_MC_stat(std::sqrt(sumw2)),
        n_sig_scaled(nsigscaled),
        n_bkg(nbkg),
        n_bkg_err(nbkgerr)
      { }

      /// Default constructor
      SignalRegionData() : SignalRegionData("", 0.0, 0.0, 0.0, 0.0, 0.0) {}

      /// Consistency check
      bool check() const
      {
        bool consistent = true;
        /// @todo Add SR consistency checks
        return consistent;
      }

      /// The ratio of scaled to unscaled yields is undefined when weights cancel.
      void scale_signal(double factor)
      {
        n_sig_scaled = factor * n_sig_MC;
        zero_signal_scale = factor;
      }

      /// Uncertainty calculators
      double scalefactor() const { return n_sig_MC == 0 ? zero_signal_scale : n_sig_scaled / n_sig_MC; }

      double calc_n_sig_MC_err() const
      {
        return sqrt( n_sig_MC_stat * n_sig_MC_stat + n_sig_MC_sys * n_sig_MC_sys );
      }

      double calc_n_sig_scaled_err() const { return std::abs(scalefactor()) * calc_n_sig_MC_err(); }

      /// A net zero yield can still carry MC uncertainty.
      bool has_signal() const { return n_sig_MC != 0.0 || calc_n_sig_scaled_err() != 0.0; }

      double calc_n_sigbkg_err() const
      {
        double n_sig_scaled_err = calc_n_sig_scaled_err();
        return sqrt( n_sig_scaled_err * n_sig_scaled_err + n_bkg_err * n_bkg_err );
      }

      void combine_SR_MC_signal(const SignalRegionData& other)
      {
        n_sig_MC += other.n_sig_MC;
        n_sig_MC_stat = std::hypot(n_sig_MC_stat, other.n_sig_MC_stat);
        // Match the quadrature used for per-event weight errors in EventCounter.
        n_sig_MC_sys = std::hypot(n_sig_MC_sys, other.n_sig_MC_sys);
        accepted_event_ids.insert(accepted_event_ids.end(), other.accepted_event_ids.begin(), other.accepted_event_ids.end());
        has_event_records = has_event_records && other.has_event_records;
      }

      /// Acceptance records follow the actual SR result, including aliases.
      std::vector<unsigned int> accepted_event_ids;
      bool has_event_records = false;

      /// @todo Set up a more complete system of getters/setters and make the member variables private

      /// @name Signal region specification
      //@{
      std::string sr_label; ///< A label for the particular signal region of the analysis
      //@}

      /// @name Signal region data
      //@{
      double n_obs; ///< The number of events passing selection for this signal region as reported by the experiment
      double n_sig_MC; ///< Sum of simulated event weights passing selection for this signal region
      double n_sig_MC_sys; ///< The absolute systematic error of n_sig_MC
      double n_sig_MC_stat; ///< The absolute statistical (MC) error of n_sig_MC
      double zero_signal_scale = 1.0; ///< Normalisation for a zero net MC yield
      double n_sig_scaled; ///< n_sig_MC, scaled to luminosity * cross-section
      double n_bkg; ///< The number of standard model events expected to pass the selection for this signal region, as reported by the experiment.
      double n_bkg_err; ///< The absolute error of n_bkg
      //@}

    };

  }
}
