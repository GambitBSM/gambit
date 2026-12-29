# CBS multifile acceptance materials

The [CBS development ledger](../../doc/CBS_CLI_DEVELOPMENT_LEDGER.md#cutflow-运行记录)
records the Cutflow runs, including the outstanding split-file comparisons and
the cross-section uncertainty missing from the generated two-process card.
Static material-generation tests can run without a CBS or backend executable:

```sh
python3 ColliderBit/tests/test_multifile_materials.py
```

## Generated suite

`cbs_multifile_acceptance.py` requires PyYAML. By default it only prepares a new
suite. It reads a prefix of a real HepMC2 sample, preserving particle histories,
and assigns artificial positive weights `[0.5, 1, 2, 5]` and a toy cross section
of 5 pb. The other weight deliberately has a different event dependence. Generator
numbers are all set to 7 to check that CBS does not deduplicate them. Original
sample files are never changed. Fixtures are control/statistics tests, not EWino
physics predictions.

A 96-event suite with 26 cards has already been prepared at
`P.Zhu/CBS_multifile_acceptance`. To prepare another directory:

```sh
python3 ColliderBit/tests/cbs_multifile_acceptance.py \
  --directory /tmp/my-cbs-multifile-suite \
  --input /path/to/real_events.hepmc.gz --events 96
```

After the maintainer rebuild, explicitly execute its automated subset:

```sh
python3 ColliderBit/tests/cbs_multifile_acceptance.py \
  --directory P.Zhu/CBS_multifile_acceptance --run --with-measurements
```

An existing directory is reused from its manifest; preparation never overwrites
it. The runner saves a separate `CBS.log` per case and writes `acceptance-results.json`.
Cases use one OpenMP thread except `split_parallel`, which requests four threads
with `OMP_THREAD_LIMIT=2` and five events per batch. It checks physical and logical
event coverage and reconstructs each SR from its own accepted IDs, since a change
of thread count can change stochastic detector decisions. An expected invalid
input must exit with status 1 and produce no JSON. A crash fails the check.
The runner never builds anything. Only use `--run` with the rebuilt binary.

For positive cases the oracle reads the generated weights independently,
reconstructs the expected process scales from the YAML cross sections and
per-process weight sums, and uses CBS's source/accepted-event IDs to check each
SR's sumW, sumW2, yield and MC error. A test with no accepted signal events fails
as inconclusive; increase `--events` in a new suite rather than interpreting all
zero bins as a weighted-statistics success. Input normalisation tests deliberately
use zero supplied weight systematic uncertainty.

Cases cover single-file, unequal three-way split, plain/gzip, nominal-name
reordering, common weight rescaling, legacy `event_file`, two physical processes,
missing/duplicate weight names, negative/zero/non-finite weights, empty/bad header,
truncated gzip trailer, CRC failure, missing listing footer, changing beams, and
duplicate files. Joint whole/split/two-process cards exercise search+Rivet+Contur.
Their JSON should show one Contur evaluation per collider.

## Independent Rivet and Contur comparison

Preparation also writes `reference_nominal.hepmc.gz`,
`reference_two_processes.hepmc.gz`, and `rivet_reference_commands.sh`. These have
exactly the normalised nominal weights, unique event IDs and 5 pb cross section
expected at the Rivet interface, with one weight channel. They are small,
independent reference inputs rather than concatenations of unnormalised original
files. In the maintainer's working Rivet/Contur environment:

```sh
sh P.Zhu/CBS_multifile_acceptance/rivet_reference_commands.sh

yodadiff -t 1e-8 \
  P.Zhu/CBS_multifile_acceptance/reference.yoda \
  P.Zhu/CBS_multifile_acceptance/joint_split_run/GAMBIT_collider_measurements_CBS_pp_13TeV.yoda

yodadiff -t 1e-8 \
  P.Zhu/CBS_multifile_acceptance/reference_two_processes.yoda \
  P.Zhu/CBS_multifile_acceptance/joint_two_processes_run/GAMBIT_collider_measurements_CBS_pp_13TeV.yoda
```

Compare raw `_EVTCOUNT`, `_XSEC`, sumW/sumW2 and representative histograms as well
as the final prediction. Do not use `--normalize` to hide a cross-section mismatch.
Evaluate each reference YODA with Contur's same backend version, database and
settings; compare its LLR after the GAMBIT `-0.5` conversion, pool LLRs and tags.
A CLI Contur invocation is `contur --nomultip -q reference.yoda`; use an isolated
output directory. Its text summary is supplementary: retain the API dictionary
if a numerical pool/tag comparison is needed.

## Remaining maintainer checks

The automatic subset does not certify the whole acceptance matrix. The manifest
explicitly lists the following outstanding runtime evidence:

- **V07**: run `joint_tiny1.yaml`, `joint_tiny2.yaml`, `joint_tiny3.yaml` with
  `OMP_NUM_THREADS=8 OMP_DYNAMIC=FALSE` from separate output directories. Inspect
  their YODA event counters for N=1/2/3. Contur may explicitly reject a tiny sample
  with no usable pools; that is not a valid zero constraint and is not an automatic
  V07 pass. Confirm the Rivet counter before interpreting that rejection.
- **V08**: rerun with multiple threads and compare event totals and normalisation
  exactly within floating tolerance. Compare stochastic detector yields with an
  appropriate statistical tolerance, not bitwise equality. Inspect a case where
  thread 0 has no events if runtime scheduling produces it.
- **V09/V10**: independent Rivet and Contur checks above, including backend output
  field/type validation and no-useful-measurements behaviour. Missing fields,
  `None`, non-finite LLRs and missing tags must be explicit errors.
- **CBS-12**: supply real samples at two collider energies and matching searches.
  Verify separate event counts, cross sections, one Contur evaluation per collider,
  disjoint-pool combination and repeated-pool rejection. The suite does not forge
  an 8 TeV sample by editing beams on a 13 TeV physical event.
- **V13**: run `yaml_files/CBS_SUSYRun2_HepMC.yaml` on all 30,000 events. Preserve
  the full JSON and logs, verify all 38 searches and actual Rivet list, and compare
  results/normalisation with the independent references.

`event_scheduling.cpp` is a maintainer-run OpenMP check for `MCLoopInfo`. It covers
batch limits, concurrent EOF reports, cancellation, no progress, and count and ID
consistency when event recording is enabled or disabled.

`weighted_event_counter.cpp` is a separate maintainer-run C++ unit check for
`EventCounter` reset/merge, Poisson sum(w²), systematic separation and
`SignalRegionData` scaling. Build it with the configured ColliderBit, HEPUtils,
Eigen and FastJet include/link flags when performing the manual build. It is not
registered as a physics analysis or part of the CBS production target.


## Cutflow validation

Use a build with `-DCUTFLOW=ON`. In CBS, enable `settings.check_cutflow` for
JSON and use `screen_output: true` with `report: full` for the same table on
screen. In GAMBIT, set `check_cutflow: true` in the options of `RunMC`.
A build with cutflows compiled out rejects an explicit request at startup.

Each path starts with the events entering the analysis. A row records the
number of fills `n`, the sum of effective weights `sumW` (also `count`), and
the sum of squared effective weights `sumW2`. Process mixing scales the two
moments by the weight factor and its square. The final `yield_factor` is the
physical luminosity times cross section per generated event. Only the columns
`yield` and `mc_stat` include it. A missing parent or a zero denominator gives
a null ratio and a reason. No path is booked for an analysis without cutflows.

Link `cutflow_lifecycle.cpp` with the configured ColliderBit and Utils objects
and dependencies. Check both compile modes. The enabled build also exercises
the 7/3/4 SR photon variants, repeated collection, reset, a worker with no
events, merging unequal processes, branch parents, signed cancellation and
repeated reference normalization. The disabled path checks that a diagnostic
argument that would throw is never evaluated and physical SRs are still filled.

For a CBS integration check prepare a **new** suite directory with `--template`
pointing at a card with `settings.check_cutflow: true` and an analysis that
accepts events from the fixture without additional SR efficiency weights.
For example, select only `ATLAS_SUSY_2018_22` with appropriate 13 TeV input.
The suite compares the same single-thread input with collection off and on.
It checks initial moments from the event file, physical scale, efficiencies
and optional reference yields, including split, parallel, unequal-process
and checkpoint recovery cases. For this fixture it also compares each path's
last row with the matching SR. Across different thread counts compare input
moments exactly up to roundoff and allow stochastic detector decisions.

### ATLAS SUSY 2018-22 reference samples

Merge only the matching fragment into the existing CBS settings. These are
the historical comparison targets, in events. The optional `reference_yield`
column rescales the combined sample at the named cut. Changing a target does
not require rerunning the event loop and must leave physical results unchanged.

Direct squark decay, m(squark) = 1200 GeV and m(N1) = 600 GeV.

```yaml
settings:
  check_cutflow: true
  cutflow_references:
    ATLAS_SUSY_2018_22:
      2j-1600: {cut: "Pre-sel + MET + pT1 + meff", target: 1423}
      2j-2200: {cut: "Pre-sel + MET + pT1 + meff", target: 1423}
      2j-2800: {cut: "Pre-sel + MET + pT1 + meff", target: 1423}
```

Direct gluino decay, m(gluino) = 1400 GeV and m(N1) = 1000 GeV.

```yaml
settings:
  check_cutflow: true
  cutflow_references:
    ATLAS_SUSY_2018_22:
      4j-1000: {cut: "Pre-sel + MET + pT1 + meff", target: 1787}
      4j-2200: {cut: "Pre-sel + MET + pT1 + meff", target: 1787}
      4j-3400: {cut: "Pre-sel + MET + pT1 + meff", target: 1787}
      5j-1600: {cut: "Pre-sel + MET + pT1 + meff", target: 1787}
```

One-step decay, m(squark) = 800 GeV, m(C1) = 600 GeV and m(N1) = 400 GeV.

```yaml
settings:
  check_cutflow: true
  cutflow_references:
    ATLAS_SUSY_2018_22:
      6j-1000: {cut: "Pre-sel + MET + pT1 + meff", target: 2651}
      6j-2200: {cut: "Pre-sel + MET + pT1 + meff", target: 2651}
      6j-3400: {cut: "Pre-sel + MET + pT1 + meff", target: 2651}
```

### Worker exception regression

The full-card rerun must also confirm that an unexpected worker exception is
reported on the main thread with collider/iteration/thread and analysis context,
rather than aborting with `uncaught exception of type int`. A failure must not be
reported as a successfully completed partial prediction. No search or Rivet
analysis was disabled by this repair.

An exception after Rivet handlers have been allocated must also exit cleanly
with status 1, without a second crash in `Rivet::Log::getLog` during process
teardown. The loop now releases surviving handlers on both normal return and
exception unwinding, before Rivet's thread-local log maps are destroyed. This
error-path integration check and the full-card rerun remain maintainer checks;
source inspection is not evidence of a successful runtime test.

## macOS Rivet / Python installation regression

`python3 cmake/tests/rivet_installation.py` applies the repository patch to
pristine files from the existing Rivet download archive in a temporary directory.
It checks that the native library is installed before plugins/Python, the macOS
`.so` backend name aliases the installed `.dylib`, and the Python install recipe
corrects the installed extension rather than its build-tree copy. It never
configures, compiles, imports a backend, or modifies the installed backend.

The 2026-10-28 maintainer run reached 30,000 events but Contur's Python Rivet
loader reported all 63 requested analyses missing. Read-only `otool -L` showed
that installed `rivet/core.so` still used `src/.libs/libRivet.dylib`, while CBS
loaded a separate `local/lib/libRivet.so` copy; `local/lib/libRivet.dylib` was
absent. Contur then had no likelihood blocks and failed while iterating `None`.
The source patch now installs one native library and corrects the Python path.
Contur backend initialization also checks for an empty Python analysis registry
before the CBS event loop. This check does not replace full physics validation.

For the currently configured LLVM toolchain, the maintainer can rebuild with:

```sh
cmake --preset cbs-llvm
cmake --build build --target rivet_4.1.0 -j 8
cmake --build --preset cbs-llvm -j 8
./CBS ./yaml_files/CBS_SUSYRun2_HepMC.yaml
```

No compiler-family switch or `--fresh` is needed for this existing LLVM cache.
The changed patch activates the existing pristine-source preparation step;
do not manually patch the installed tree. The installed `.so` should resolve to
`local/lib/libRivet.dylib`, and `otool -L` on the installed Python `rivet/core.so`
should reference that installed library, with no Rivet dependency under
`src/.libs`. A successful full run still requires a complete JSON and usable
Contur pools, not just the absence of missing-analysis warnings.
