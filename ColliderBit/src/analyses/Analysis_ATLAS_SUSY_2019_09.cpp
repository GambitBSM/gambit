///
///  \author Are Raklev
///  \date 2021 July
///
///  \author Pengxuan Zhu
///  \date 2026 January
///  Update: Unified Cutflows Class 
///
///
/// Based on the three-lepton search with the full Run 2 data set presented in 2106.01676.
///
/// For the Wh search the DFOS SRs are not included as they rely on an E_T^miss significance cut
/// where the resolution of the indivdual objects used for E_T^miss is needed (see ATLAS-CONF-2018-038).
/// This is currently not supported by the event simulation in BuckFast.
///
/// The Recursive Jigsaw (RJR) signal regions are not included in this implementation as they are not
/// statistically independent from the rest of the signal regions, and believed to not be competitve in terms of
/// exclusion power.
///
/// TODO: WZ off-shell SRs
///  *********************************************

// Old Analysis Name: ATLAS_13TeV_3LEP_139invfb


#include "gambit/ColliderBit/analyses/Analysis.hpp"
#include "gambit/ColliderBit/ATLASEfficiencies.hpp"
#include "gambit/ColliderBit/analyses/AnalysisMacros.hpp"

using namespace std;

// Renamed from:
//        Analysis_ATLAS_13TeV_3LEP_139invfb

namespace Gambit
{
  namespace ColliderBit
  {

    class Analysis_ATLAS_SUSY_2019_09 : public Analysis
    {

    protected:
    private:
      // Internally used Z-mass
      double mZ = 91.1876; // [GeV]

    public:

      // Required detector sim
      static constexpr const char *detector = "ATLAS";

      Analysis_ATLAS_SUSY_2019_09()
      {

        // Signal region map
        // WZ on-shell
        _counters["SR-WZ-1"] = EventCounter("SR-WZ-1");
        _counters["SR-WZ-2"] = EventCounter("SR-WZ-2");
        _counters["SR-WZ-3"] = EventCounter("SR-WZ-3");
        _counters["SR-WZ-4"] = EventCounter("SR-WZ-4");
        _counters["SR-WZ-5"] = EventCounter("SR-WZ-5");
        _counters["SR-WZ-6"] = EventCounter("SR-WZ-6");
        _counters["SR-WZ-7"] = EventCounter("SR-WZ-7");
        _counters["SR-WZ-8"] = EventCounter("SR-WZ-8");
        _counters["SR-WZ-9"] = EventCounter("SR-WZ-9");
        _counters["SR-WZ-10"] = EventCounter("SR-WZ-10");
        _counters["SR-WZ-11"] = EventCounter("SR-WZ-11");
        _counters["SR-WZ-12"] = EventCounter("SR-WZ-12");
        _counters["SR-WZ-13"] = EventCounter("SR-WZ-13");
        _counters["SR-WZ-14"] = EventCounter("SR-WZ-14");
        _counters["SR-WZ-15"] = EventCounter("SR-WZ-15");
        _counters["SR-WZ-16"] = EventCounter("SR-WZ-16");
        _counters["SR-WZ-17"] = EventCounter("SR-WZ-17");
        _counters["SR-WZ-18"] = EventCounter("SR-WZ-18");
        _counters["SR-WZ-19"] = EventCounter("SR-WZ-19");
        _counters["SR-WZ-20"] = EventCounter("SR-WZ-20");
        // Wh
        _counters["SR-Wh-1"] = EventCounter("SR-Wh-1");
        _counters["SR-Wh-2"] = EventCounter("SR-Wh-2");
        _counters["SR-Wh-3"] = EventCounter("SR-Wh-3");
        _counters["SR-Wh-4"] = EventCounter("SR-Wh-4");
        _counters["SR-Wh-5"] = EventCounter("SR-Wh-5");
        _counters["SR-Wh-6"] = EventCounter("SR-Wh-6");
        _counters["SR-Wh-7"] = EventCounter("SR-Wh-7");
        _counters["SR-Wh-8"] = EventCounter("SR-Wh-8");
        _counters["SR-Wh-9"] = EventCounter("SR-Wh-9");
        _counters["SR-Wh-10"] = EventCounter("SR-Wh-10");
        _counters["SR-Wh-11"] = EventCounter("SR-Wh-11");
        _counters["SR-Wh-12"] = EventCounter("SR-Wh-12");
        _counters["SR-Wh-13"] = EventCounter("SR-Wh-13");
        _counters["SR-Wh-14"] = EventCounter("SR-Wh-14");
        _counters["SR-Wh-15"] = EventCounter("SR-Wh-15");
        _counters["SR-Wh-16"] = EventCounter("SR-Wh-16");
        _counters["SR-Wh-17"] = EventCounter("SR-Wh-17");
        _counters["SR-Wh-18"] = EventCounter("SR-Wh-18");
        _counters["SR-Wh-19"] = EventCounter("SR-Wh-19");
        //      _counters["SR-Wh-DFOS-1"] = EventCounter("SR-Wh-DFOS-1");
        //      _counters["SR-Wh-DFOS-2"] = EventCounter("SR-Wh-DFOS-2");
        // WZ off-shell


        set_analysis_name("ATLAS_SUSY_2019_09");
        set_luminosity(139.);
      }

      // Discards jets if they are within DeltaRMax of a lepton
      void JetLeptonOverlapRemoval(vector<const HEPUtils::Jet *> &jetvec, vector<const HEPUtils::Particle *> &lepvec, double DeltaRMax)
      {

        vector<const HEPUtils::Jet *> Survivors;

        for (unsigned int itjet = 0; itjet < jetvec.size(); itjet++)
        {
          bool overlap = false;
          HEPUtils::P4 jetmom = jetvec.at(itjet)->mom();
          for (unsigned int itlep = 0; itlep < lepvec.size(); itlep++)
          {
            HEPUtils::P4 lepmom = lepvec.at(itlep)->mom();
            double dR;

            dR = jetmom.deltaR_eta(lepmom);

            if (fabs(dR) <= DeltaRMax) overlap = true;
          }
          if (overlap) continue;
          Survivors.push_back(jetvec.at(itjet));
        }
        jetvec = Survivors;

        return;
      }

      // Discards leptons if they are within DeltaRMax of a jet
      void LeptonJetOverlapRemoval(vector<const HEPUtils::Particle *> &lepvec, vector<const HEPUtils::Jet *> &jetvec, double DeltaRMax)
      {

        vector<const HEPUtils::Particle *> Survivors;

        for (unsigned int itlep = 0; itlep < lepvec.size(); itlep++)
        {
          bool overlap = false;
          HEPUtils::P4 lepmom = lepvec.at(itlep)->mom();
          for (unsigned int itjet = 0; itjet < jetvec.size(); itjet++)
          {
            HEPUtils::P4 jetmom = jetvec.at(itjet)->mom();
            double dR;

            dR = jetmom.deltaR_eta(lepmom);

            if (fabs(dR) <= DeltaRMax) overlap = true;
          }
          if (overlap) continue;
          Survivors.push_back(lepvec.at(itlep));
        }
        lepvec = Survivors;

        return;
      }

      void book_diagnostics() override
      {
        // Book named (non-SR) benchmark cutflows for diagnostics
        #define ATLAS_SUSY_2019_09_BM_CUTS_WZ \
                      "Total events", \
                      "Total events x leptonic BR", \
                      "Total events x leptonic BR x lepton filter", \
                      "Leptons + ETmiss", \
                      "nSFOS", \
                      "Trigger", \
                      "n_bjets = 0", \
                      "m_ll > 12 GeV", \
                      "|m_3l-m_Z| > 15 GeV", \
                      "75 GeV < m_ll < 105 GeV", \
                      "\twith MC to data weight", \
                      "n_jets = 0", \
                      "\t100 GeV < m_T < 160 GeV", \
                      "\t\tSR^WZ-1", \
                      "\t\tSR^WZ-2", \
                      "\t\tSR^WZ-3", \
                      "\t\tSR^WZ-4", \
                      "\tm_T > 160 GeV", \
                      "\t\tSR^WZ-5", \
                      "\t\tSR^WZ-6", \
                      "\t\tSR^WZ-7", \
                      "\t\tSR^WZ-8", \
                      "SR^WZ_0j", \
                      "n_jets > 0, H_T < 200 GeV", \
                      "\t100 GeV < m_T < 160 GeV", \
                      "\t\tSR^WZ-9", \
                      "\t\tSR^WZ-10", \
                      "\t\tSR^WZ-11", \
                      "\t\tSR^WZ-12", \
                      "\tm_T > 160 GeV", \
                      "\t\tSR^WZ-13", \
                      "\t\tSR^WZ-14", \
                      "\t\tSR^WZ-15", \
                      "\t\tSR^WZ-16", \
                      "n_jets > 0, H_T > 200 GeV", \
                      "H_T^lep < 350 GeV", \
                      "\tm_T > 100 GeV", \
                      "\t\tSR^WZ-17", \
                      "\t\tSR^WZ-18", \
                      "\t\tSR^WZ-19", \
                      "\t\tSR^WZ-20", \
                      "SR^WZ_nj"

        #define ATLAS_SUSY_2019_09_BM_CUTS_Wh \
                      "Total events", \
                      "Total events x leptonic BR", \
                      "Total events x leptonic BR x lepton filter", \
                      "Leptons + ETmiss", \
                      "Trigger", \
                      "n_bjets = 0", \
                      "nSFOS > 0", \
                      "m_ll > 12 GeV", \
                      "|m_3l-m_Z| > 15 GeV", \
                      "with MC to data weight", \
                      "m_ll < 75 GeV", \
                      "\tn_jets = 0", \
                      "\t\tSR^Wh-1", \
                      "\t\tSR^Wh-2", \
                      "\t\tSR^Wh-3", \
                      "\t\tSR^Wh-4", \
                      "\t\tSR^Wh-5", \
                      "\t\tSR^Wh-6", \
                      "\t\tSR^Wh-7", \
                      "\tn_jets > 0, H_T < 200 GeV", \
                      "\t\tSR^Wh-8", \
                      "\t\tSR^Wh-9", \
                      "\t\tSR^Wh-10", \
                      "\t\tSR^Wh-11", \
                      "\t\tSR^Wh-12", \
                      "\t\tSR^Wh-13", \
                      "\t\tSR^Wh-14", \
                      "\t\tSR^Wh-15", \
                      "\t\tSR^Wh-16", \
                      "\t\tSR^Wh-17", \
                      "\t\tSR^Wh-18", \
                      "\t\tSR^Wh-19"

                define_cutflow("BM::WZ_300_200", {ATLAS_SUSY_2019_09_BM_CUTS_WZ},
                       {-1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 13, 13, 13, 12, 18, 18, 18, 18, 12, 11, 24, 25, 25, 25, 25, 24, 30, 30, 30, 30, 11, 35, 36, 37, 37, 37, 37, 11});
                define_cutflow("BM::WZ_600_100", {ATLAS_SUSY_2019_09_BM_CUTS_WZ},
                       {-1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 13, 13, 13, 12, 18, 18, 18, 18, 12, 11, 24, 25, 25, 25, 25, 24, 30, 30, 30, 30, 11, 35, 36, 37, 37, 37, 37, 11});
                define_cutflow("BM::Wh_190_60", {ATLAS_SUSY_2019_09_BM_CUTS_Wh},
                       {-1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 12, 12, 12, 12, 12, 12, 11, 20, 20, 20, 20, 20, 20, 20, 20, 20, 10, 10, 10});

        #undef ATLAS_SUSY_2019_09_BM_CUTS_WZ
        #undef ATLAS_SUSY_2019_09_BM_CUTS_Wh
      }

      //
      // Main event analysis
      //
      void run(const HEPUtils::Event *event)
      {
        //
        // Baseline objects
        //

        // Get the missing energy in the event
        double met = event->met();
        HEPUtils::P4 metVec = event->missingmom();

        // Baseline electrons
        int nFilterLeptons = 0; // This is just for checking ATLAS event generation
        vector<const HEPUtils::Particle *> baselineElectrons;
        for (const HEPUtils::Particle *electron : event->electrons())
        {
          if (electron->pT() > 4.5 && fabs(electron->eta()) < 2.47)
          {
            nFilterLeptons++;
            baselineElectrons.push_back(electron);
          }
        }
        // Apply electron reconstruction efficiency from 1908.00005
        applyEfficiency(baselineElectrons, ATLAS::eff1DEl.at("EGAM_2018_01_Recon"));
        // Baseline muons
        vector<const HEPUtils::Particle *> baselineMuons;
        int nHighEtaMuons = 0;
        for (const HEPUtils::Particle *muon : event->muons())
        {
          if (muon->pT() > 3. && fabs(muon->eta()) < 2.5)
          {
            baselineMuons.push_back(muon);
            nFilterLeptons++;
          }
          if (muon->pT() > 3. && fabs(muon->eta()) > 2.5 && fabs(muon->eta()) < 2.7) { nHighEtaMuons++; }
        }
        // Apply muon ID efficiency from "Medium" criteria in 2012.00578
        applyEfficiency(baselineMuons, ATLAS::eff1DMu.at("MUON_2018_03_ID_Medium"));

        // Number of baseline leptons used in preselection
        // This also counts muons in 2.5 < |\eta| < 2.7
        int nBaselineLeptons = baselineElectrons.size() + baselineMuons.size() + nHighEtaMuons;

        // Baseline jets
        vector<const HEPUtils::Jet *> baselineJets;
        for (const HEPUtils::Jet *jet : event->jets("antikt_R04"))
        {
          if (jet->pT() > 20. && fabs(jet->eta()) < 4.5) baselineJets.push_back(jet);
        }

        //
        // Overlap removal
        //

        // Remove jets \Delta R < 0.2 from electrons
        JetLeptonOverlapRemoval(baselineJets, baselineElectrons, 0.2);
        // Remove leptons \Delta R < 0.4 from jets
        LeptonJetOverlapRemoval(baselineElectrons, baselineJets, 0.4);
        LeptonJetOverlapRemoval(baselineMuons, baselineJets, 0.4);

        //
        // Signal objects (and isolation)
        //

        // Apply cuts to get signal electrons
        // Apply electron ID efficiency from "Medium" criteria in 1908.00005
        applyEfficiency(baselineElectrons, ATLAS::eff1DEl.at("EGAM_2018_01_ID_Medium"));
        // Apply electron isolation efficiency from "Tight" criteria in 1908.00005
        applyEfficiency(baselineElectrons, ATLAS::eff1DEl.at("EGAM_2018_01_Iso_Tight"));
        // Apply muon isolation efficiency from "Tight" criteria in 2012.00578
        applyEfficiency(baselineMuons, ATLAS::eff1DMu.at("MUON_2018_03_Iso_Tight"));

        // Signal jets
        vector<const HEPUtils::Jet *> signalJets;
        for (const HEPUtils::Jet *jet : baselineJets)
        {
          if (fabs(jet->eta()) < 2.8) { signalJets.push_back(jet); }
        }

        // Jet properties
        int njets = signalJets.size();
        double HT = scalarSumPt(signalJets);

        // b-jets
        double btag = 0.85;
        double cmisstag = 1 / 2.7;
        double misstag = 1. / 25.;
        int nb = 0;
        for (const HEPUtils::Jet *jet : signalJets)
        {
          // Kinematics criteria for candidate b-jets
          if (fabs(jet->eta()) < 2.5)
          {
            // Tag b-jet
            if (jet->btag() && random_bool(btag)) nb++;
            // Misstag c-jet
            else if (!jet->btag() && jet->ctag() && random_bool(cmisstag)) nb++;
            // Misstag light jet
            else if (!jet->btag() && !jet->ctag() && random_bool(misstag)) nb++;
          }
        }

        // Joint vector for leptons
        vector<const HEPUtils::Particle *> leptons;
        leptons = baselineElectrons;
        leptons.insert(leptons.end(), baselineMuons.begin(), baselineMuons.end());
        // Sort leptons by pT
        sortByPt(leptons);
        size_t nLeptons = leptons.size();

        // Check lepton properties
        bool bpT1 = false;
        bool bpT2 = false;
        bool bpT3 = false;
        // double pT3 = 0;
        if (nLeptons == 3 && nBaselineLeptons == 3)
        {
          if (leptons[0]->pT() > 25.) bpT1 = true;
          if (leptons[1]->pT() > 20.) bpT2 = true;
          if (leptons[2]->pT() > 10.) bpT3 = true;
          // if( leptons[2]->pT() > 10.) {bpT3 = true; pT3 = leptons[2]->pT();}
        }
        bool bLeptons = bpT1 && bpT2 && bpT3;

        // Identify the roles of the leptons
        bool bSFOS = false;
        int iZ1 = -1;
        int iZ2 = -1;
        int iW = -1;
        double dmZ = 999.;
        double mll = 0;
        double mlll = 0;
        double mT = 0;
        double HTlep = 999.;
        // Only bother if we have three OK leptons
        if (bLeptons)
        {
          // Find SFOS from Z under given criteria
          for (int i = 0; i < 3; i++)
          {
            for (int j = 0; j < 3; j++)
            {
              // Check for SFOS
              if (leptons[i]->pid() + leptons[j]->pid() == 0)
              {
                // Check invariant mass
                double mll_test = (leptons[i]->mom() + leptons[j]->mom()).m();
                if (fabs(mll_test - mZ) < dmZ)
                {
                  iZ1 = i;
                  iZ2 = j;
                  dmZ = fabs(mll_test - mZ);
                  mll = mll_test;
                  bSFOS = true;
                }
              }
            }
          }

          // Find lepton from W
          if (iZ1 == 0 && iZ2 == 1) iW = 2;
          if (iZ1 == 1 && iZ2 == 2) iW = 0;
          if (iZ1 == 0 && iZ2 == 2) iW = 1;

          // If SFOS pair from Z and W-lepton found, calculate some kinematics
          if (bSFOS && iW != -1)
          {
            HEPUtils::P4 plW = leptons[iW]->mom();
            mlll = (leptons[iZ1]->mom() + leptons[iZ2]->mom() + plW).m();
            // Calculate m_T between W-lepton and missing momentum vector
            mT = sqrt(2. * plW.pT() * met * (1. - cos(plW.deltaPhi(metVec))));
            HTlep = leptons[iZ1]->pT() + leptons[iZ2]->pT() + plW.pT();
          }
        }
        // cout << iZ1 << " " << iZ2 << " " << iW << " " << mll << endl;

        //
        // Count signal region events
        //

        // Weights for trigger efficiency and MC to data comparison
        // Taken from benchmark points (conservative choice)
        double weight_trigger_WZ = 0.98;
        double weight_trigger_Wh = 0.96;
        double weight_SR1_8_WZ = 0.96;
        double weight_SR9_16_WZ = 0.94;
        double weight_SR17_20_WZ = 0.89;
        double weight_SR_SFOS_Wh = 0.94;
        // double weight_SR_DFOS_Wh = 0.98;

        // First exclusive regions
        // Pre-selection for WZ on-shell SRs
        bool bPreselWZ = bLeptons && met > 50 && bSFOS && nb == 0 && mll > 12 && fabs(mlll - mZ) > 15 && mll > 75 && mll < 105;
        if (bPreselWZ)
        {
          // Zero jet SRs
          if (njets == 0)
          {
            double weight = event->weight() * weight_trigger_WZ * weight_SR1_8_WZ;
            if (mT > 100 && mT < 160)
            {
              if (met < 100) _counters.at("SR-WZ-1").add_event(event, weight, 0.0);
              if (met > 100 && met < 150) _counters.at("SR-WZ-2").add_event(event, weight, 0.0);
              if (met > 150 && met < 200) _counters.at("SR-WZ-3").add_event(event, weight, 0.0);
              if (met > 200) _counters.at("SR-WZ-4").add_event(event, weight, 0.0);
            }
            if (mT > 160)
            {
              if (met < 150) _counters.at("SR-WZ-5").add_event(event, weight, 0.0);
              if (met > 150 && met < 200) _counters.at("SR-WZ-6").add_event(event, weight, 0.0);
              if (met > 200 && met < 350) _counters.at("SR-WZ-7").add_event(event, weight, 0.0);
              if (met > 350) _counters.at("SR-WZ-8").add_event(event, weight, 0.0);
            }
          }
          if (njets > 0 && HT < 200)
          {
            double weight = event->weight() * weight_trigger_WZ * weight_SR9_16_WZ;
            if (mT > 100 && mT < 160)
            {
              if (met > 100 && met < 150) _counters.at("SR-WZ-9").add_event(event, weight, 0.0);
              if (met > 150 && met < 250) _counters.at("SR-WZ-10").add_event(event, weight, 0.0);
              if (met > 250 && met < 300) _counters.at("SR-WZ-11").add_event(event, weight, 0.0);
              if (met > 300) _counters.at("SR-WZ-12").add_event(event, weight, 0.0);
            }
            if (mT > 160)
            {
              if (met < 150) _counters.at("SR-WZ-13").add_event(event, weight, 0.0);
              if (met > 150 && met < 250) _counters.at("SR-WZ-14").add_event(event, weight, 0.0);
              if (met > 250 && met < 400) _counters.at("SR-WZ-15").add_event(event, weight, 0.0);
              if (met > 400) _counters.at("SR-WZ-16").add_event(event, weight, 0.0);
            }
          }
          if (njets > 0 && HT > 200 && HTlep < 350)
          {
            double weight = event->weight() * weight_trigger_WZ * weight_SR17_20_WZ;
            if (mT > 100)
            {
              if (met > 150 && met < 200) _counters.at("SR-WZ-17").add_event(event, weight, 0.0);
              if (met > 200 && met < 300) _counters.at("SR-WZ-18").add_event(event, weight, 0.0);
              if (met > 300 && met < 400) _counters.at("SR-WZ-19").add_event(event, weight, 0.0);
              if (met > 400) _counters.at("SR-WZ-20").add_event(event, weight, 0.0);
            }
          }
        }
        // Pre-selection for Wh SRs
        bool bPreselWh = bLeptons && met > 50 && nb == 0;
        if (bPreselWh)
        {
          // SFOS SRs
          if (bSFOS && mll > 12 && fabs(mlll - mZ) > 15)
          {
            double weight = event->weight() * weight_trigger_Wh * weight_SR_SFOS_Wh;
            if (njets == 0 && mll < 75)
            {
              if (mT < 100)
              {
                if (met < 100) _counters.at("SR-Wh-1").add_event(event, weight, 0.0);
                if (met > 100 && met < 150) _counters.at("SR-Wh-2").add_event(event, weight, 0.0);
                if (met > 150) _counters.at("SR-Wh-3").add_event(event, weight, 0.0);
              }
              if (mT > 100 && mT < 160)
              {
                if (met < 100) _counters.at("SR-Wh-4").add_event(event, weight, 0.0);
                if (met > 100) _counters.at("SR-Wh-5").add_event(event, weight, 0.0);
              }
              if (mT > 160)
              {
                if (met < 100) _counters.at("SR-Wh-6").add_event(event, weight, 0.0);
                if (met > 100) _counters.at("SR-Wh-7").add_event(event, weight, 0.0);
              }
            }
            if (njets > 0 && mll < 75 && HT < 200)
            {
              if (mT < 50)
              {
                if (met < 100) _counters.at("SR-Wh-8").add_event(event, weight, 0.0);
              }
              if (mT > 50 && mT < 100)
              {
                if (met < 100) _counters.at("SR-Wh-9").add_event(event, weight, 0.0);
              }
              if (mT < 100)
              {
                if (met > 100 && met < 150) _counters.at("SR-Wh-10").add_event(event, weight, 0.0);
                if (met > 150) _counters.at("SR-Wh-11").add_event(event, weight, 0.0);
              }
              if (mT > 100 && mT < 160)
              {
                if (met < 100) _counters.at("SR-Wh-12").add_event(event, weight, 0.0);
                if (met > 100 && met < 150) _counters.at("SR-Wh-13").add_event(event, weight, 0.0);
                if (met > 150) _counters.at("SR-Wh-14").add_event(event, weight, 0.0);
              }
              if (mT > 160)
              {
                if (met < 150) _counters.at("SR-Wh-15").add_event(event, weight, 0.0);
                if (met > 150) _counters.at("SR-Wh-16").add_event(event, weight, 0.0);
              }
            }
            // Pengxuan: Fixed Signal Region bug 19-Jan-2026
            if (njets == 0 && mll > 105)
            {
              if (mT > 100)
              {
                if (met < 100) _counters.at("SR-Wh-17").add_event(event, weight, 0.0);
                if (met > 100 && met < 200) _counters.at("SR-Wh-18").add_event(event, weight, 0.0);
                if (met > 200) _counters.at("SR-Wh-19").add_event(event, weight, 0.0);
              }
            }
          }
        }
        // // DFOS SRs
        // if(!bSFOS)
        // {
        //   double weight = event->weight()*weight_trigger_Wh*weight_SR_DFOS_Wh;
        //   // TODO: Needs E_T^miss significance reconstruction
        // }

      if (cutflow_enabled())
      {
        {
          // --- Cutflow diagnostics: WZ_300_200 (booked as BM::WZ_300_200) ---
          const double base_weight = event->weight();
          {

            // Linear prefix: j=0..4 (event weight)
            {
              std::vector<bool> cuts01 = {
                  true,                           // j==0: Total events
                  true,                           // j==1: Total events x leptonic BR (applied later in scaling)
                  (nFilterLeptons > 1),           // j==2
                  (bLeptons && met > 50),         // j==3
                  (bLeptons && met > 50 && bSFOS) // j==4
              };
              record_cuts("BM::WZ_300_200", 1, cuts01, base_weight);
            }

            // Linear prefix: j=5..9 (trigger weight)
            {
              std::vector<bool> cuts59 = {
                  (bLeptons && met > 50 && bSFOS),                                                // j==5
                  (bLeptons && met > 50 && bSFOS && nb == 0),                                     // j==6
                  (bLeptons && met > 50 && bSFOS && nb == 0 && mll > 12),                         // j==7
                  (bLeptons && met > 50 && bSFOS && nb == 0 && mll > 12 && fabs(mlll - mZ) > 15), // j==8
                  (bPreselWZ)                                                                     // j==9
              };
              record_cuts("BM::WZ_300_200", 6, cuts59, base_weight * weight_trigger_WZ);
            }

            // Branching part (fill by explicit cut index icut=j+1)
            const double w_0j = base_weight * weight_trigger_WZ * weight_SR1_8_WZ;
            const double w_nj = base_weight * weight_trigger_WZ * weight_SR9_16_WZ;
            const double w_ht = base_weight * weight_trigger_WZ * weight_SR17_20_WZ;

            // j==10: with MC to data weight
            const double w_mc2data = (njets == 0) ? w_0j : (HT < 200) ? w_nj : w_ht; // HT >= 200
            if (bPreselWZ) record_cut("BM::WZ_300_200", 10 + 1, w_mc2data);

            // 0-jet branch: j==11..22
            if ((bPreselWZ && njets == 0)) record_cut("BM::WZ_300_200", 11 + 1, w_0j);
            if ((bPreselWZ && njets == 0 && mT > 100 && mT < 160)) record_cut("BM::WZ_300_200", 12 + 1, w_0j);
            if ((bPreselWZ && njets == 0 && mT > 100 && mT < 160 && met > 50 && met < 100)) record_cut("BM::WZ_300_200", 13 + 1, w_0j);
            if ((bPreselWZ && njets == 0 && mT > 100 && mT < 160 && met > 100 && met < 150)) record_cut("BM::WZ_300_200", 14 + 1, w_0j);
            if ((bPreselWZ && njets == 0 && mT > 100 && mT < 160 && met > 150 && met < 200)) record_cut("BM::WZ_300_200", 15 + 1, w_0j);
            if ((bPreselWZ && njets == 0 && mT > 100 && mT < 160 && met > 200)) record_cut("BM::WZ_300_200", 16 + 1, w_0j);
            if ((bPreselWZ && njets == 0 && mT > 160)) record_cut("BM::WZ_300_200", 17 + 1, w_0j);
            if ((bPreselWZ && njets == 0 && mT > 160 && met > 50 && met < 150)) record_cut("BM::WZ_300_200", 18 + 1, w_0j);
            if ((bPreselWZ && njets == 0 && mT > 160 && met > 150 && met < 200)) record_cut("BM::WZ_300_200", 19 + 1, w_0j);
            if ((bPreselWZ && njets == 0 && mT > 160 && met > 200 && met < 350)) record_cut("BM::WZ_300_200", 20 + 1, w_0j);
            if ((bPreselWZ && njets == 0 && mT > 160 && met > 350)) record_cut("BM::WZ_300_200", 21 + 1, w_0j);
            if ((bPreselWZ && njets == 0 && mT > 100 && met > 50)) record_cut("BM::WZ_300_200", 22 + 1, w_0j);

            // n-jet, low HT branch: j==23..33
            if ((bPreselWZ && njets > 0 && HT < 200)) record_cut("BM::WZ_300_200", 23 + 1, w_nj);
            if ((bPreselWZ && njets > 0 && HT < 200 && mT > 100 && mT < 160)) record_cut("BM::WZ_300_200", 24 + 1, w_nj);
            if ((bPreselWZ && njets > 0 && HT < 200 && mT > 100 && mT < 160 && met > 100 && met < 150)) record_cut("BM::WZ_300_200", 25 + 1, w_nj);
            if ((bPreselWZ && njets > 0 && HT < 200 && mT > 100 && mT < 160 && met > 150 && met < 250)) record_cut("BM::WZ_300_200", 26 + 1, w_nj);
            if ((bPreselWZ && njets > 0 && HT < 200 && mT > 100 && mT < 160 && met > 250 && met < 300)) record_cut("BM::WZ_300_200", 27 + 1, w_nj);
            if ((bPreselWZ && njets > 0 && HT < 200 && mT > 100 && mT < 160 && met > 300)) record_cut("BM::WZ_300_200", 28 + 1, w_nj);
            if ((bPreselWZ && njets > 0 && HT < 200 && mT > 160)) record_cut("BM::WZ_300_200", 29 + 1, w_nj);
            if ((bPreselWZ && njets > 0 && HT < 200 && mT > 160 && met > 50 && met < 150)) record_cut("BM::WZ_300_200", 30 + 1, w_nj);
            if ((bPreselWZ && njets > 0 && HT < 200 && mT > 160 && met > 150 && met < 250)) record_cut("BM::WZ_300_200", 31 + 1, w_nj);
            if ((bPreselWZ && njets > 0 && HT < 200 && mT > 160 && met > 250 && met < 400)) record_cut("BM::WZ_300_200", 32 + 1, w_nj);
            if ((bPreselWZ && njets > 0 && HT < 200 && mT > 160 && met > 400)) record_cut("BM::WZ_300_200", 33 + 1, w_nj);

            // n-jet, high HT branch: j==34..41
            if ((bPreselWZ && njets > 0 && HT > 200)) record_cut("BM::WZ_300_200", 34 + 1, w_ht);
            if ((bPreselWZ && njets > 0 && HT > 200 && HTlep < 350)) record_cut("BM::WZ_300_200", 35 + 1, w_ht);
            if ((bPreselWZ && njets > 0 && HT > 200 && HTlep < 350 && mT > 100)) record_cut("BM::WZ_300_200", 36 + 1, w_ht);
            if ((bPreselWZ && njets > 0 && HT > 200 && HTlep < 350 && mT > 100 && met > 150 && met < 200)) record_cut("BM::WZ_300_200", 37 + 1, w_ht);
            if ((bPreselWZ && njets > 0 && HT > 200 && HTlep < 350 && mT > 100 && met > 200 && met < 300)) record_cut("BM::WZ_300_200", 38 + 1, w_ht);
            if ((bPreselWZ && njets > 0 && HT > 200 && HTlep < 350 && mT > 100 && met > 300 && met < 400)) record_cut("BM::WZ_300_200", 39 + 1, w_ht);
            if ((bPreselWZ && njets > 0 && HT > 200 && HTlep < 350 && mT > 100 && met > 400)) record_cut("BM::WZ_300_200", 40 + 1, w_ht);
            if ((bPreselWZ && njets > 0 && mT > 100 && (met > 100 || (mT > 160 && met > 50) || (HTlep < 350 && met > 150)))) record_cut("BM::WZ_300_200", 41 + 1, w_ht); // TODO: Same caveat as legacy comment
          }
          // --- Cutflow diagnostics: WZ_600_100 (booked as BM::WZ_600_100) ---
          {

            // Linear prefix: j=0..4 (event weight)
            {
              std::vector<bool> cuts01 = {
                  true,                           // j==0
                  true,                           // j==1
                  (nFilterLeptons > 1),           // j==2
                  (bLeptons && met > 50),         // j==3
                  (bLeptons && met > 50 && bSFOS) // j==4
              };
              record_cuts("BM::WZ_600_100", 1, cuts01, base_weight);
            }

            // Linear prefix: j=5..9 (trigger weight)
            {
              std::vector<bool> cuts59 = {
                  (bLeptons && met > 50 && bSFOS),                                                // j==5
                  (bLeptons && met > 50 && bSFOS && nb == 0),                                     // j==6
                  (bLeptons && met > 50 && bSFOS && nb == 0 && mll > 12),                         // j==7
                  (bLeptons && met > 50 && bSFOS && nb == 0 && mll > 12 && fabs(mlll - mZ) > 15), // j==8
                  (bPreselWZ)                                                                     // j==9
              };
              record_cuts("BM::WZ_600_100", 6, cuts59, base_weight * weight_trigger_WZ);
            }

            // Branching part (fill by explicit cut index icut=j+1)
            const double w_0j = base_weight * weight_trigger_WZ * weight_SR1_8_WZ;
            const double w_nj = base_weight * weight_trigger_WZ * weight_SR9_16_WZ;
            const double w_ht = base_weight * weight_trigger_WZ * weight_SR17_20_WZ;

            // j==10
            const double w_mc2data = (njets == 0) ? w_0j : (HT < 200) ? w_nj : w_ht;
            if (bPreselWZ) record_cut("BM::WZ_600_100", 10 + 1, w_mc2data);

            // 0-jet branch: j==11..22
            if ((bPreselWZ && njets == 0)) record_cut("BM::WZ_600_100", 11 + 1, w_0j);
            if ((bPreselWZ && njets == 0 && mT > 100 && mT < 160)) record_cut("BM::WZ_600_100", 12 + 1, w_0j);
            if ((bPreselWZ && njets == 0 && mT > 100 && mT < 160 && met > 50 && met < 100)) record_cut("BM::WZ_600_100", 13 + 1, w_0j);
            if ((bPreselWZ && njets == 0 && mT > 100 && mT < 160 && met > 100 && met < 150)) record_cut("BM::WZ_600_100", 14 + 1, w_0j);
            if ((bPreselWZ && njets == 0 && mT > 100 && mT < 160 && met > 150 && met < 200)) record_cut("BM::WZ_600_100", 15 + 1, w_0j);
            if ((bPreselWZ && njets == 0 && mT > 100 && mT < 160 && met > 200)) record_cut("BM::WZ_600_100", 16 + 1, w_0j);
            if ((bPreselWZ && njets == 0 && mT > 160)) record_cut("BM::WZ_600_100", 17 + 1, w_0j);
            if ((bPreselWZ && njets == 0 && mT > 160 && met > 50 && met < 150)) record_cut("BM::WZ_600_100", 18 + 1, w_0j);
            if ((bPreselWZ && njets == 0 && mT > 160 && met > 150 && met < 200)) record_cut("BM::WZ_600_100", 19 + 1, w_0j);
            if ((bPreselWZ && njets == 0 && mT > 160 && met > 200 && met < 350)) record_cut("BM::WZ_600_100", 20 + 1, w_0j);
            if ((bPreselWZ && njets == 0 && mT > 160 && met > 350)) record_cut("BM::WZ_600_100", 21 + 1, w_0j);
            if ((bPreselWZ && njets == 0 && mT > 100 && met > 50)) record_cut("BM::WZ_600_100", 22 + 1, w_0j);

            // n-jet, low HT branch: j==23..33
            if ((bPreselWZ && njets > 0 && HT < 200)) record_cut("BM::WZ_600_100", 23 + 1, w_nj);
            if ((bPreselWZ && njets > 0 && HT < 200 && mT > 100 && mT < 160)) record_cut("BM::WZ_600_100", 24 + 1, w_nj);
            if ((bPreselWZ && njets > 0 && HT < 200 && mT > 100 && mT < 160 && met > 100 && met < 150)) record_cut("BM::WZ_600_100", 25 + 1, w_nj);
            if ((bPreselWZ && njets > 0 && HT < 200 && mT > 100 && mT < 160 && met > 150 && met < 250)) record_cut("BM::WZ_600_100", 26 + 1, w_nj);
            if ((bPreselWZ && njets > 0 && HT < 200 && mT > 100 && mT < 160 && met > 250 && met < 300)) record_cut("BM::WZ_600_100", 27 + 1, w_nj);
            if ((bPreselWZ && njets > 0 && HT < 200 && mT > 100 && mT < 160 && met > 300)) record_cut("BM::WZ_600_100", 28 + 1, w_nj);
            if ((bPreselWZ && njets > 0 && HT < 200 && mT > 160)) record_cut("BM::WZ_600_100", 29 + 1, w_nj);
            if ((bPreselWZ && njets > 0 && HT < 200 && mT > 160 && met > 50 && met < 150)) record_cut("BM::WZ_600_100", 30 + 1, w_nj);
            if ((bPreselWZ && njets > 0 && HT < 200 && mT > 160 && met > 150 && met < 250)) record_cut("BM::WZ_600_100", 31 + 1, w_nj);
            if ((bPreselWZ && njets > 0 && HT < 200 && mT > 160 && met > 250 && met < 400)) record_cut("BM::WZ_600_100", 32 + 1, w_nj);
            if ((bPreselWZ && njets > 0 && HT < 200 && mT > 160 && met > 400)) record_cut("BM::WZ_600_100", 33 + 1, w_nj);

            // n-jet, high HT branch: j==34..41
            if ((bPreselWZ && njets > 0 && HT > 200)) record_cut("BM::WZ_600_100", 34 + 1, w_ht);
            if ((bPreselWZ && njets > 0 && HT > 200 && HTlep < 350)) record_cut("BM::WZ_600_100", 35 + 1, w_ht);
            if ((bPreselWZ && njets > 0 && HT > 200 && HTlep < 350 && mT > 100)) record_cut("BM::WZ_600_100", 36 + 1, w_ht);
            if ((bPreselWZ && njets > 0 && HT > 200 && HTlep < 350 && mT > 100 && met > 150 && met < 200)) record_cut("BM::WZ_600_100", 37 + 1, w_ht);
            if ((bPreselWZ && njets > 0 && HT > 200 && HTlep < 350 && mT > 100 && met > 200 && met < 300)) record_cut("BM::WZ_600_100", 38 + 1, w_ht);
            if ((bPreselWZ && njets > 0 && HT > 200 && HTlep < 350 && mT > 100 && met > 300 && met < 400)) record_cut("BM::WZ_600_100", 39 + 1, w_ht);
            if ((bPreselWZ && njets > 0 && HT > 200 && HTlep < 350 && mT > 100 && met > 400)) record_cut("BM::WZ_600_100", 40 + 1, w_ht);
            if ((bPreselWZ && njets > 0 && mT > 100 && (met > 100 || (mT > 160 && met > 50) || (HTlep < 350 && met > 150)))) record_cut("BM::WZ_600_100", 41 + 1, w_ht); // TODO: Same caveat as legacy comment
          }

          // --- Cutflow diagnostics: Wh_190_60 (booked as BM::Wh_190_60) ---
          {

            // Linear prefix: j=0..3 (event weight)
            {
              std::vector<bool> cuts03 = {
                  true,                  // j==0: Total events
                  true,                  // j==1: Total events x leptonic BR (applied later in scaling)
                  (nFilterLeptons > 1),  // j==2
                  (bLeptons && met > 50) // j==3
              };
              record_cuts("BM::Wh_190_60", 1, cuts03, base_weight);
            }

            // Trigger + object-level cuts: j=4..8 (trigger weight)
            {
              std::vector<bool> cuts48 = {
                  (bLeptons && met > 50),                                                        // j==4: Trigger (handled via weight)
                  (bLeptons && met > 50 && nb == 0),                                             // j==5
                  (bLeptons && met > 50 && nb == 0 && bSFOS),                                    // j==6: nSFOS > 0
                  (bLeptons && met > 50 && nb == 0 && bSFOS && mll > 12),                        // j==7
                  (bLeptons && met > 50 && nb == 0 && bSFOS && mll > 12 && fabs(mlll - mZ) > 15) // j==8
              };
              record_cuts("BM::Wh_190_60", 5, cuts48, base_weight * weight_trigger_Wh);
            }

            // From "MC to data weight" onwards we include the SFOS MC-to-data weight
            const double w_sfos = base_weight * weight_trigger_Wh * weight_SR_SFOS_Wh;
            const bool bWhSFOS = (bLeptons && met > 50 && nb == 0 && bSFOS && mll > 12 && fabs(mlll - mZ) > 15);

            // j==9: with MC to data weight
            if (bWhSFOS) record_cut("BM::Wh_190_60", 9 + 1, w_sfos);

            // j==10: m_ll < 75 GeV
            if ((bWhSFOS && mll < 75)) record_cut("BM::Wh_190_60", 10 + 1, w_sfos);

            // 0-jet, low mll branch
            if ((bWhSFOS && mll < 75 && njets == 0)) record_cut("BM::Wh_190_60", 11 + 1, w_sfos);
            if ((bWhSFOS && mll < 75 && njets == 0 && mT < 100 && met < 100)) record_cut("BM::Wh_190_60", 12 + 1, w_sfos);              // SR-Wh-1
            if ((bWhSFOS && mll < 75 && njets == 0 && mT < 100 && met > 100 && met < 150)) record_cut("BM::Wh_190_60", 13 + 1, w_sfos); // SR-Wh-2
            if ((bWhSFOS && mll < 75 && njets == 0 && mT < 100 && met > 150)) record_cut("BM::Wh_190_60", 14 + 1, w_sfos);              // SR-Wh-3
            if ((bWhSFOS && mll < 75 && njets == 0 && mT > 100 && mT < 160 && met < 100)) record_cut("BM::Wh_190_60", 15 + 1, w_sfos);  // SR-Wh-4
            if ((bWhSFOS && mll < 75 && njets == 0 && mT > 100 && mT < 160 && met > 100)) record_cut("BM::Wh_190_60", 16 + 1, w_sfos);  // SR-Wh-5
            if ((bWhSFOS && mll < 75 && njets == 0 && mT > 160 && met < 100)) record_cut("BM::Wh_190_60", 17 + 1, w_sfos);              // SR-Wh-6
            if ((bWhSFOS && mll < 75 && njets == 0 && mT > 160 && met > 100)) record_cut("BM::Wh_190_60", 18 + 1, w_sfos);              // SR-Wh-7

            // n-jet, low HT, low mll branch
            if ((bWhSFOS && mll < 75 && njets > 0 && HT < 200)) record_cut("BM::Wh_190_60", 19 + 1, w_sfos);
            if ((bWhSFOS && mll < 75 && njets > 0 && HT < 200 && mT < 50 && met < 100)) record_cut("BM::Wh_190_60", 20 + 1, w_sfos);                           // SR-Wh-8
            if ((bWhSFOS && mll < 75 && njets > 0 && HT < 200 && mT > 50 && mT < 100 && met < 100)) record_cut("BM::Wh_190_60", 21 + 1, w_sfos);               // SR-Wh-9
            if ((bWhSFOS && mll < 75 && njets > 0 && HT < 200 && mT < 100 && met > 100 && met < 150)) record_cut("BM::Wh_190_60", 22 + 1, w_sfos);             // SR-Wh-10
            if ((bWhSFOS && mll < 75 && njets > 0 && HT < 200 && mT < 100 && met > 150)) record_cut("BM::Wh_190_60", 23 + 1, w_sfos);                          // SR-Wh-11
            if ((bWhSFOS && mll < 75 && njets > 0 && HT < 200 && mT > 100 && mT < 160 && met < 100)) record_cut("BM::Wh_190_60", 24 + 1, w_sfos);              // SR-Wh-12
            if ((bWhSFOS && mll < 75 && njets > 0 && HT < 200 && mT > 100 && mT < 160 && met > 100 && met < 150)) record_cut("BM::Wh_190_60", 25 + 1, w_sfos); // SR-Wh-13
            if ((bWhSFOS && mll < 75 && njets > 0 && HT < 200 && mT > 100 && mT < 160 && met > 150)) record_cut("BM::Wh_190_60", 26 + 1, w_sfos);              // SR-Wh-14
            if ((bWhSFOS && mll < 75 && njets > 0 && HT < 200 && mT > 160 && met < 150)) record_cut("BM::Wh_190_60", 27 + 1, w_sfos);                          // SR-Wh-15
            if ((bWhSFOS && mll < 75 && njets > 0 && HT < 200 && mT > 160 && met > 150)) record_cut("BM::Wh_190_60", 28 + 1, w_sfos);                          // SR-Wh-16

            // High-m_ll (m_ll > 105) region as in the SR list (kept consistent with the existing analysis code intent)
            if ((bWhSFOS && njets == 0 && mll > 105 && mT > 100 && met < 100)) record_cut("BM::Wh_190_60", 29 + 1, w_sfos);              // SR-Wh-17
            if ((bWhSFOS && njets == 0 && mll > 105 && mT > 100 && met > 100 && met < 200)) record_cut("BM::Wh_190_60", 30 + 1, w_sfos); // SR-Wh-18
            if ((bWhSFOS && njets == 0 && mll > 105 && mT > 100 && met > 200)) record_cut("BM::Wh_190_60", 31 + 1, w_sfos);              // SR-Wh-19
          }
        }
      }

    } // End of event analysis

    void collect_results()
    {

      // Fill a results object with the results for each SR
      // WZ on-shell
      add_result(SignalRegionData(_counters.at("SR-WZ-1"), 331., {314., 33.}));
      add_result(SignalRegionData(_counters.at("SR-WZ-2"), 31., {35., 6.}));
      add_result(SignalRegionData(_counters.at("SR-WZ-3"), 3., {4.1, 1.0}));
      add_result(SignalRegionData(_counters.at("SR-WZ-4"), 2., {1.2, 0.5}));
      add_result(SignalRegionData(_counters.at("SR-WZ-5"), 42., {58., 5.}));
      add_result(SignalRegionData(_counters.at("SR-WZ-6"), 7., {8.0, 0.9}));
      add_result(SignalRegionData(_counters.at("SR-WZ-7"), 3., {5.8, 1.0}));
      add_result(SignalRegionData(_counters.at("SR-WZ-8"), 1., {0.8, 0.4}));
      add_result(SignalRegionData(_counters.at("SR-WZ-9"), 77., {90., 20.}));
      add_result(SignalRegionData(_counters.at("SR-WZ-10"), 11., {13.4, 2.4}));
      add_result(SignalRegionData(_counters.at("SR-WZ-11"), 0., {0.5, 0.4}));
      add_result(SignalRegionData(_counters.at("SR-WZ-12"), 0., {0.49, 0.24}));
      add_result(SignalRegionData(_counters.at("SR-WZ-13"), 111., {89., 11.}));
      add_result(SignalRegionData(_counters.at("SR-WZ-14"), 19., {16.0, 1.4}));
      add_result(SignalRegionData(_counters.at("SR-WZ-15"), 5., {2.8, 0.6}));
      add_result(SignalRegionData(_counters.at("SR-WZ-16"), 1., {1.3, 0.27}));
      add_result(SignalRegionData(_counters.at("SR-WZ-17"), 13., {13.7, 2.6}));
      add_result(SignalRegionData(_counters.at("SR-WZ-18"), 9., {9.2, 1.3}));
      add_result(SignalRegionData(_counters.at("SR-WZ-19"), 3., {2.3, 0.4}));
      add_result(SignalRegionData(_counters.at("SR-WZ-20"), 1., {1.09, 0.13}));
      // Wh
      add_result(SignalRegionData(_counters.at("SR-Wh-1"), 152., {136., 13.}));
      add_result(SignalRegionData(_counters.at("SR-Wh-2"), 14., {13.5, 1.7}));
      add_result(SignalRegionData(_counters.at("SR-Wh-3"), 8., {4.3, 0.9}));
      add_result(SignalRegionData(_counters.at("SR-Wh-4"), 47., {50., 5.}));
      add_result(SignalRegionData(_counters.at("SR-Wh-5"), 6., {4.3, 0.7}));
      add_result(SignalRegionData(_counters.at("SR-Wh-6"), 15., {20.2, 2.1}));
      add_result(SignalRegionData(_counters.at("SR-Wh-7"), 19., {16.0, 2.1}));
      add_result(SignalRegionData(_counters.at("SR-Wh-8"), 113., {108., 13.}));
      add_result(SignalRegionData(_counters.at("SR-Wh-9"), 184., {180., 17.}));
      add_result(SignalRegionData(_counters.at("SR-Wh-10"), 28., {31., 4.}));
      add_result(SignalRegionData(_counters.at("SR-Wh-11"), 5., {6.6, 0.9}));
      add_result(SignalRegionData(_counters.at("SR-Wh-12"), 82., {90., 11.}));
      add_result(SignalRegionData(_counters.at("SR-Wh-13"), 16., {18.7, 2.6}));
      add_result(SignalRegionData(_counters.at("SR-Wh-14"), 4., {2.5, 0.7}));
      add_result(SignalRegionData(_counters.at("SR-Wh-15"), 51., {46., 7.}));
      add_result(SignalRegionData(_counters.at("SR-Wh-16"), 5., {9.8, 1.6}));
      add_result(SignalRegionData(_counters.at("SR-Wh-17"), 37., {43., 7.}));
      add_result(SignalRegionData(_counters.at("SR-Wh-18"), 7., {12.6, 1.7}));
      add_result(SignalRegionData(_counters.at("SR-Wh-19"), 4., {1.8, 0.4}));
      //        add_result(SignalRegionData(_counters.at("SR-Wh-DFOS-1"),  10., {  4.5,  0.8}));
      //        add_result(SignalRegionData(_counters.at("SR-Wh-DFOS-2"),  10., {  7.0,  2.3}));
      // WZ off-shell

    }

    void analysis_specific_reset()
    {
      // Clear signal regions
      for (auto &pair : _counters) { pair.second.reset(); }
    }
  };

  // Factory fn
  DEFINE_ANALYSIS_FACTORY(ATLAS_SUSY_2019_09)

} // namespace ColliderBit
} // namespace Gambit

/*

 Cut flow for WZ_300_200
 Event scaling factor: 0.00882
     GAMBIT    MC error  ATLAS    Ratio    Cut
 0:  53779.10    0    53784.00    1.00    Total events
 1:  1763.95    3.94    1760.00    1.00    Total events x leptonic BR
 2:  1316.94    3.41    1322.00    1.00    Total events x leptonic BR x lepton filter
 3:  250.74    1.49    227.00    1.10    Leptons + ETmiss
 4:  250.01    1.48    226.00    1.11    nSFOS
 5:  245.01    1.47    222.00    1.10    Trigger
 6:  230.30    1.43    209.00    1.10    n_bjets = 0
 7:  230.30    1.43    209.00    1.10    m_ll > 12 GeV
 8:  220.60    1.39    203.00    1.09    |m_3l-m_Z| > 15 GeV
 9:  211.67    1.37    196.00    1.08    75 GeV < m_ll < 105 GeV
 10:  203.20    1.34    186.00    1.09    MC to data weight
 11:  88.25    0.88    76.40    1.16    n_jets = 0
 12:  28.91    0.50    26.70    1.08      100 GeV < m_T < 160 GeV
 13:  22.71    0.45    20.90    1.09        SR^WZ-1
 14:  5.13    0.21    4.86    1.06        SR^WZ-2
 15:  0.84    0.09    0.78    1.07        SR^WZ-3
 16:  0.23    0.05    0.14    1.66        SR^WZ-4
 17:  6.12    0.23    5.80    1.06      m_T > 160 GeV
 18:  5.92    0.23    4.64    1.28        SR^WZ-5
 19:  0.16    0.04    0.16    0.99        SR^WZ-6
 20:  0.05    0.02    0.00    inf        SR^WZ-7
 21:  0.00    0.00    0.00    nan        SR^WZ-8
 22:  35.03    0.56    31.40    1.12    SR^WZ_0j
 23:  91.32    0.90    97.50    0.94    n_jets > 0, H_T < 200 GeV
 24:  28.83    0.50    29.60    0.97      100 GeV < m_T < 160 GeV
 25:  9.78    0.29    8.75    1.12        SR^WZ-9
 26:  3.79    0.18    3.46    1.10        SR^WZ-10
 27:  0.11    0.03    0.54    0.21        SR^WZ-11
 28:  0.10    0.03    0.00    inf        SR^WZ-12
 29:  8.99    0.28    9.50    0.95      m_T > 160 GeV
 30:  7.15    0.25    7.19    0.99        SR^WZ-13
 31:  1.82    0.13    1.53    1.19        SR^WZ-14
 32:  0.02    0.01    0.09    0.27        SR^WZ-15
 33:  0.00    0.00    0.00    nan        SR^WZ-16
 34:  20.10    0.42    22.20    0.91    n_jets > 0, H_T > 200 GeV
 35:  19.11    0.41    20.90    0.91    H_T^lep < 350 GeV
 36:  9.55    0.29    10.80    0.88      m_T > 100 GeV
 37:  2.02    0.13    2.53    0.80        SR^WZ-17
 38:  3.39    0.17    3.12    1.09        SR^WZ-18
 39:  1.58    0.12    1.09    1.45        SR^WZ-19
 40:  0.95    0.09    1.13    0.84        SR^WZ-20
 41:  31.49    0.53    29.40    1.07    SR^WZ_nj

 Cut flow for WZ_600_100
 Event weight: 0.00184
 0:  2799.07    2799.00    1.00    Total events
 1:  91.81    92.00    1.00    Total events x leptonic BR
 2:  72.24    69.00    1.05    Total events x leptonic BR x lepton filter
 3:  26.00    23.90    1.09    Leptons + ETmiss
 4:  25.82    23.70    1.09    nSFOS
 5:  25.82    23.30    1.11    Trigger
 6:  24.28    21.90    1.11    n_bjets = 0
 7:  24.27    21.90    1.11    m_ll > 12 GeV
 8:  24.02    21.70    1.11    |m_3l-m_Z| > 15 GeV
 9:  21.67    20.10    1.08    75 < m_ll < 105
 10:  21.67    19.20    1.13    MC to data weight
 11:  9.60    7.72    1.24    n_jets = 0
 12:  1.32    0.90    1.47      100 < m_T < 160
 13:  0.10    0.09    1.14        SR^WZ-1
 14:  0.17    0.11    1.59        SR^WZ-2
 15:  0.22    0.16    1.37        SR^WZ-3
 16:  0.82    0.54    1.53        SR^WZ-4
 17:  6.40    5.11    1.25      m_T > 160 GeV
 18:  0.50    0.37    1.35        SR^WZ-5
 19:  0.58    0.49    1.19        SR^WZ-6
 20:  2.73    2.21    1.24        SR^WZ-7
 21:  2.59    2.14    1.21        SR^WZ-8
 22:  7.72    6.11    1.26    SR^WZ_0j
 23:  9.61    9.90    0.97    n_jets > 0, H_T < 200 GeV
 24:  1.20    1.19    1.01      100 < m_T < 160
 25:  0.17    0.17    0.97        SR^WZ-9
 26:  0.34    0.32    1.05        SR^WZ-10
 27:  0.15    0.15    0.97        SR^WZ-11
 28:  0.43    0.38    1.12        SR^WZ-12
 29:  6.43    6.80    0.95      m_T > 160 GeV
 30:  0.48    0.49    0.97        SR^WZ-13
 31:  1.43    1.37    1.04        SR^WZ-14
 32:  2.71    2.77    0.98        SR^WZ-15
 33:  1.81    1.69    1.07        SR^WZ-16
 34:  2.46    2.40    1.03    n_jets > 0, H_T > 200 GeV
 35:  0.70    0.65    1.07    H_T^lep < 350 GeV
 36:  0.49    0.47    1.04      m_T > 100 GeV
 37:  0.03    0.02    1.47        SR^WZ-17
 38:  0.11    0.11    1.00        SR^WZ-18
 39:  0.11    0.12    0.90        SR^WZ-19
 40:  0.19    0.13    1.48        SR^WZ-20
 41:  9.36    7.80    1.20    SR^WZ_nj

 Cut flow for Wh_190_60
 Event scaling factor: 0.0211
     GAMBIT    MC error  ATLAS    Ratio    Cut
 0:  303527.35    0    303527.00    1.00    Total events
 1:  8438.06    0    10927.00    0.77    Total events x leptonic BR
 2:  1027.84    4.66    1174.00    0.88    Total events x leptonic BR x lepton filter
 3:  207.75    2.09    192.00    1.08    Leptons + ETmiss
 4:  199.44    2.05    186.00    1.07    Trigger
 5:  188.82    2.00    171.00    1.10    n_bjets = 0
 6:  143.14    1.74    137.00    1.04    nSFOS > 0
 7:  138.70    1.71    133.00    1.04    m_ll > 12 GeV
 8:  112.54    1.54    110.00    1.02    |m_3l-m_Z| > 15 GeV
 9:  105.78    1.49    104.00    1.02    with MC to data weight
 10:  61.03    1.13    56.20    1.09    m_ll < 75 GeV
 11:  29.81    0.79    22.30    1.34      n_jets = 0
 12:  10.72    0.48    8.26    1.30        SR^Wh-1
 13:  2.07    0.21    1.57    1.32        SR^Wh-2
 14:  0.72    0.12    0.50    1.45        SR^Wh-3
 15:  7.04    0.39    5.97    1.18        SR^Wh-4
 16:  2.40    0.22    1.64    1.46        SR^Wh-5
 17:  3.43    0.27    2.67    1.28        SR^Wh-6
 18:  3.43    0.27    2.75    1.25        SR^Wh-7
 19:  25.28    0.73    26.50    0.95      n_jets > 0, H_T < 200 GeV
 20:  2.91    0.25    2.95    0.99        SR^Wh-8
 21:  5.01    0.32    5.28    0.95        SR^Wh-9
 22:  2.89    0.25    1.59    1.82        SR^Wh-10
 23:  1.16    0.16    0.63    1.84        SR^Wh-11
 24:  4.30    0.30    5.55    0.78        SR^Wh-12
 25:  2.27    0.22    2.91    0.78        SR^Wh-13
 26:  0.82    0.13    0.68    1.20        SR^Wh-14
 27:  4.57    0.31    5.48    0.83        SR^Wh-15
 28:  1.35    0.17    1.39    0.97        SR^Wh-16
 29:  1.68    0.19    1.73    0.97        SR^Wh-17
 30:  2.00    0.21    1.36    1.47        SR^Wh-18
 31:  0.17    0.06    0.08    2.14        SR^Wh-19

 */
