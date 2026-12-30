
# Introduction
The emulator system in GAMBIT provides on-the-go training of machine learning models for expensive GAMBIT functions, in order to replace the real calculations with emulator predictions once the emulator is confident enough. 
The system runs alongside GAMBIT on separate MPI processes, and is launched at startup using MPMD (Multiple Program, Multiple Data). Each emulated capability launches a separate emulator executable called EGG, which runs Python emulator plugins. 

The user can create new emulatable capabilities or make existing capabilities emulatable, as long as the capability does not require a loop manager (or can be run on several OpenMP threads). New emulators can be created by designing a Python emulator plugin, as described below. 

The emulator system can be used in two ways:

1. Emulating the full likelihood function.
2. Emulating individual capabilities.


# Quick start examples

### Emulating the full likelihood
Regardless of what GAMBIT modules and capabilities we use in a run, the likelihood function as a whole can be emulated. This requires no additional functions, but is built into the framework, so any example inifile can be used in this example (most simple is the `emulator_test_likelihood.yaml`). To emulate the likelihood, we only need to activate emulation by adding the emulator section in the inifile and running the correct commandline arguments.

A minimal example of the yaml settings with the existing **pygptreeo** plugin is:
```yaml
Emulation:

  use_emulator:
  - LogLike

  emulators:
    LogLike:
      plugin: pygptreeo
      train: true
      predict: true
      uncertainty:
        - 0.01
      pre_trained: false
      timeout: 300
      # plugin settings:
      max_cache_size: 50
      Nbar: 30
      theta: 1e-4
      split_position_method: median
      split_dimension_criteria: max_variance
      retrain_every_n_points: 10
      use_calibrated_sigma: true
      splitting_strategy: gradual
      model_filename: loglike_pred_model.joblib
      
```

To run the spartan example with only emulating the likelihood, we can use the following command:
```bash
mpirun -np 4 ./gambit -f yaml_files/emulator_test_likelihood.yaml : -np 2 ./egg -c LogLike
```

### Two emulated capabilities example
Emulation of one or more physics capabilities requires the implementation of *translation functions*, as described [below](#making-capabilities-emulatable). A simple example using the `ExampleBit_A` module to emulate two capabilities is already implemented in `ExampleBit_A`. 
We consider the two capabilities `nevents_pred` and `lnL_gaussian` in `ExampleBit_A`, and in this example they both use the same example **pygptreeo** emulator plugin as in the likelihood example. Each emulatable capability needs its own block with emulator settings, and can be specified in the following way:

```yaml

Emulation:

  use_emulator:
  - nevents_pred
  - lnL_gaussian

  emulators:
    nevents_pred:
      plugin: pygptreeo
      ...
    lnL_gaussian:
      plugin: pygptreeo
      ...

```

To run the example with two capabilities emulated at the same time, one can use the following command:
```bash
mpirun -np 4 ./gambit -f yaml_files/two_emulators_spartan.yaml : -np 2 ./egg -c nevents_pred : -np 2 ./egg -c lnL_gaussian
```

# Running emus
In order to use emulation on already emulatable capabilities, one needs to construct the commandline arguments including specifying MPI configuration and constructing the emulator section of the yaml/inifile.

## Commandline arguments

The emulator system is MPI parallelized through a MPMD (Multiple Program, Multiple Data) design, and can be launched using a colon syntax `mpirun -np N1 ./executable1 : -np N2 ./executable2`. Here the executables are launched separately, each with its specified number of MPI processes (`N1` and `N2`). No new processes are spawned for the emulators; they are allocated at start-up. 

The emulator system is designed to work with one or more MPI processes, regardless of the number of MPI processes used for the main GAMBIT executable. The design of the emulator plugin decides how the MPI processes of the emulator are utilized, but a typical setup is one MPI process for training the emulator and one for prediction. 

We must launch one instance of the `egg` executable for each capability we want to emulate. The syntax `./egg -c <capability_name>` is used to tell each instance of `egg` which capability it is emulating, e.g.:
```bash
mpirun -np N ./gambit ... : -np N1 ./egg -c <capability_name_1> : -np N2 ./egg -c <capability_name_2>
```
Run `./egg -h` for a complete overview of options.

Alternatively, on clusters that use `srun`, use `srun --multi-prog` with a config file listing which MPI processes run which executable (`gambit` first, `egg` last). E.g. for 224 MPI processes (222 for `gambit` and 2 for `egg`), `multiprog.conf` is
```
0-221 ./gambit -f yaml_files/MSSM_Higgs95_scan.yaml
222-223 ./egg -c getSusHi_h_xsec_total
```
launched with `srun --mpi=pmix --multi-prog multiprog.conf` and `#SBATCH --ntasks=224`. The ranges must add up to the total number of tasks. See `run_gambit_emu.sbatch` for a full job script.

## Inifile (yaml setup)
The inifile has to include emulator-specific settings for each capability. In a dedicated `Emulation` block in the yaml file we list the capabilities we want to emulate, and specify the emulator plugin settings for each one.

The general set-up of such an inifile section is as follows:
```yaml
Emulation:
  use_emulator:
  - capability1
  - capability2

  emulators:
    capability1:
      plugin: plugin_name
      train: true/false
      pre_trained: true/false
      predict: true/false
      uncertainty:
        - 0.01
      timeout: 300
      plugin_settings: ...

    capability2: 
      plugin: plugin_name
      train: true/false
      pre_trained: true/false
      predict: true/false
      uncertainty:
        - 0.01
      timeout: 300 
      plugin_settings: ...

```

For each capability we must specify the plugin, and whether it will be used for training, predicting, and whether we are using a pre-trained emulator. We must also specify the uncertainty threshold for the capability. In cases where a capability involves multiple emulator outputs, an uncertainty threshold must be specificed for each emulator output. All emulator outputs must be within their uncertainty threshold for the emulator result to be accepted by GAMBIT.

It is also possible to specify a timeout (the default is 300s), after which the run shuts down if there is no reply from the emulator side. This is to ensure that freezes in the emulator framework or miscommunication with the main processes cause the entire run to abort.


# Making capabilities emulatable

To declare a gambit function as emulatable for a given capability, the macro `START_FUNCTION_EMULATABLE(return type)` within the rollcall header entry is required (as opposed to the standard `START_FUNCTION(return type)` declaration).

```
  #define FUNCTION function_name           // Name of an observable function
    START_FUNCTION_EMULATABLE(double)      // This function calculates a double precision variable
  #undef FUNCTION
```
This will expand to declare functions for translating between emulator and capability inputs, and threshold functions used to determine whether the emulator prediction satisfies uncertainty requirements.

## Defining translation functions
The emulators only accept input in the form of vectors of doubles. If the input to the capability is of a different form, for example a set of different values, the user needs to define a translation function for converting from whichever format into a vector of doubles. This should be defined in the module namespace as `capability_EmulatorTranslateInput(std::vector<double> &input)`. 

The predicted output for the capability is also a vector of doubles, and requires a translation function to the capability's output format. This is defined in the module namespace as a function called `capability_EmulatorTranslatePrediction(std::vector<double>& prediction, std::vector<double>& uncertainty, type& result)`, which takes the prediction and prediction uncertainty, and inserts the values into the correct format in `result`.  

During training both the input and the target value (with uncertainty) need to be translated before sending it to the emulator training function. The function `capability_EmulatorTranslateTarget(std::vector<double>& target, type& result, std::vector<double>& uncertainty)` takes the result from the capability evaluation (with uncertainty if possible), and inserts it into a target vector of doubles. 

## Defining a threshold function (optional)
The function for accepting or rejecting the emulator prediction can also be user specified, but there is a default threshold function which automatically compares the uncertainty of the prediction to the uncertainty threshold specified in the yaml file. 

To create a threshold function for a capability, the module namespace must include a function called `capability_EmulatorCheckThreshold(str& name, std::vector<double>& uncertainty)`. The name of the capability has to be taken as an input in order to access the correct uncertainty threshold from the inifile, as well as the prediction uncertainty.


# Making emulators
## Overview
The emulator executable is called EGG (full name), and is the interface between GAMBIT and the emulator system. EGG receives messages from the GAMBIT MPI processes, evaluates the requests using the emulator plugins and sends the predictions from the emulators back to the same process. The plugin is connected to the EGG through ScannerBit's usual dlopen-based plugin interface, so a plugin may be written either in Python (via the `python` plugin) or directly in C++.

The internal usage of the allocated MPI processes for EGG is determined mainly by the plugins. The emulator system is designed so that all MPI processes corresponding to one capability's EGG receive the predict/train message, and the plugin decides what those MPI processes do internally. The most simple system is a 2 process EGG, with one process dedicated to training and one to prediction, but this is coded into the Python emulator plugin. The most important part is that only one MPI process from the EGG sends the prediction back to the waiting GAMBIT process. 

**On the GAMBIT side, exactly one prediction is expected.** If none arrive, then the process waits for a timeout period before shutting down the entire run. If two arrive, then the second prediction will be queued until that same GAMBIT rank requests a prediction next time, and will cause failure/desynchronization. A flag has to be set in the emulator plugin to determine which rank should send the message back to GAMBIT, and this is checked in EGG. If the flag is set for more than one process, this will double-stack the predictions silently, since there are currently no checks to avoid this. 

## Python plugin
When designing a Python emulator plugin, the plugin needs to include two main functions: `train` and `predict`.

The `train` function has to receive the input parameters, the training target (evaluated function output), the uncertainty of the training target and a flag. The function does not return anything, and GAMBIT is not expecting any reply. 

The `predict` function has to receive the input parameters only and a flag. If the specified rank does perform the prediction, then the flag has to be set to true in order to trigger a prediction reply in the EGG. The `predict` function has to return a vector of doubles for the prediction results and one vector of doubles for the uncertainty. If the prediction is invalid or NaN, a flag is returned to GAMBIT identifying the invalidity, and that flag can be set inside the plugin, but will automatically be added to the MPI message if the resulting prediction is NaN/inf. 

In both the `train` and `predict` functions, the plugin designer can decide how the MPI processes are utilized. In the example **pygptreeo** plugin, rank 0 is used for prediction and rank 1 for training with 2 EGG processes. With a single EGG process that process does both training and prediction. The **pygptreeo** and **rforest** plugins also support `routing: master`, where rank 0 routes all GAMBIT messages to predictor and trainer ranks (see the master routing section below). 

Examples of a minimal plugin set-up:
```py
import emulator_plugin as eplug
import numpy as np


class Test(eplug.emulator):

    __version__="1.0.0"

    def __init__(self, **options):

        super().__init__()
        print("starting test emulator plugin x")

    def train(self, x, y, sigs, flag):

        print(f"training inputed points, x: {x}; y: {y}; sigs: {sigs}, train: {flag.train}, predict: {flag.predict}")

        return

    def predict(self, x, flag):

        print(f"predicted input, x: {x}, train: {flag.train}, predict: {flag.predict}")

        flag.result = True
        
        return (np.array([3.5]), np.array([0.2]))

__plugins__={"emutest": Test}
```

## C++ plugin

An emulator plugin does not have to be written in Python. The `python` plugin used in the examples
above is itself just a C++ emulator plugin that happens to forward every call on to a Python class;
a native C++ emulator is written the same way, implementing `train`, `predict`, and two additional
overloads for master routing as four overloads of `plugin_main`.

Writing the emulator in C++ removes the Python layer entirely (no interpreter, no pybind11
conversions), so it is the right choice for an emulator that is already a C/C++ library, or one
where the per-prediction overhead matters.

### Where the file goes

Put the plugin in its own subdirectory of `ScannerBit/src/emulators/`, for example
`ScannerBit/src/emulators/mine/mine.cpp`. Any headers of your own belong in
`ScannerBit/include/gambit/ScannerBit/emulators/mine/`. This is the directory the plugin harvester
scans, so a plugin outside it will never be registered.

### Skeleton

All four `plugin_main` overloads are always required (the egg fails to load a plugin that is missing
any of them). The batch-train and master overloads are only *called* when `routing: master` is set;
for legacy-only plugins the stubs below are sufficient.

```cpp
#include "gambit/ScannerBit/emulator_plugin.hpp"
#include "gambit/ScannerBit/emulator_utils.hpp"

emulator_plugin(mine, version(1, 0, 0))
{
    // Anything declared here is the plugin's own state, and persists for the
    // lifetime of the egg process.
    MyEmulator emu;
    int my_rank;    // rank within this capability's egg (0 = master)
    int n_ranks;    // total egg ranks for this capability
    bool i_predict;

    plugin_constructor
    {
        // Settings come from this capability's yaml block (see below).
        double length_scale = get_inifile_value<double>("length_scale", 1.0);
        emu.setup(length_scale);

        // Determine this rank's position within the egg's own communicator.
        my_rank = 0; n_ranks = 1;
        #ifdef WITH_MPI
            MPI_Comm *comm = Gambit::Scanner::Plugins::plugin_info.scanComm().get_boundcomm();
            MPI_Comm_rank(*comm, &my_rank);
            MPI_Comm_size(*comm, &n_ranks);
        #endif
        i_predict = (my_rank == 0);
    }

    // ---- training (single point from GAMBIT). No reply is ever sent to GAMBIT. ----
    // 'source' is the world rank of the GAMBIT process that sent the message.
    void plugin_main(map_vector<double> x, map_vector<double> y, map_vector<double> sigs,
                     unsigned short int &flag, int source)
    {
        Gambit::Scanner::Emulator::flag_wrapper in_flag(flag, source);

        emu.add_training_point(x, y, sigs);
    }

    // ---- batch training (routing: master only): n_rows points packed row-major. ----
    // Called when the master has collected a batch and forwards it to the trainer.
    // in_flag.batch() == true and in_flag.n_rows() == n_rows.
    // For legacy-only plugins this overload is never called but must still be declared.
    void plugin_main(map_vector<double> x, map_vector<double> y, map_vector<double> sigs,
                     unsigned short int &flag, int source, int n_rows)
    {
        Gambit::Scanner::Emulator::flag_wrapper in_flag(flag, source, n_rows, true);

        // Process each row individually. x, y and sigs are flat row-major with n_rows rows.
        int n_x = x.size() / n_rows, n_y = y.size() / n_rows, n_z = sigs.size() / n_rows;
        for (int i = 0; i < n_rows; ++i)
            emu.add_training_point(x.segment(i * n_x, n_x),
                                   y.segment(i * n_y, n_y),
                                   sigs.segment(i * n_z, n_z));
    }

    // ---- master routing (routing: master only). ----
    // Called on egg rank 0 for every message from GAMBIT and on a timer (master_tick_interval)
    // with an empty message (flag == 0, source == -1). Returns (destination, n_rows, X, Y, Z):
    //   destination < 0  : nothing to forward
    //   n_rows == 0      : forward this predict request to egg rank 'destination'
    //   n_rows > 0       : send a batch of n_rows training points (row-major) to 'destination'
    // For legacy-only plugins this overload is never called but must still be declared.
    std::tuple<int, int, vector<double>, vector<double>, vector<double>>
    plugin_main(unsigned short int &flag, int source,
                map_vector<double> x, map_vector<double> y, map_vector<double> sigs)
    {
        Gambit::Scanner::Emulator::flag_wrapper in_flag(flag, source);
        vector<double> empty(0);

        // Predict: forward to a predictor rank (here always rank 0).
        if (in_flag.predict())
            return std::make_tuple(0, 0, empty, empty, empty);

        // Train: collect points and send them on as a batch when ready.
        // This stub just forwards each point immediately as a one-row batch to rank 1.
        if (in_flag.train() && n_ranks > 1)
        {
            vector<double> X(x), Y(y), Z(sigs);
            return std::make_tuple(1, 1, X, Y, Z);
        }

        return std::make_tuple(-1, 0, empty, empty, empty);  // timer tick or single-rank run
    }

    // ---- prediction. Returns (prediction, uncertainty). ----
    // 'source' is the world rank of the GAMBIT process to reply to.
    std::pair<vector<double>, vector<double>> plugin_main(map_vector<double> x,
                                                          unsigned short int &flag, int source)
    {
        Gambit::Scanner::Emulator::flag_wrapper in_flag(flag, source);

        // Ranks that are not answering return without setting RESULT; whatever
        // they return is discarded.
        if (!i_predict)
            return std::make_pair(vector<double>::Zero(1), vector<double>::Zero(1));

        vector<double> pred, unc;
        emu.predict(x, pred, unc);

        in_flag.set_result(true);        // "I am the rank that answers this request."
        // in_flag.set_not_valid(true);  // optional: answer, but tell GAMBIT not to use it.

        return std::make_pair(pred, unc);
    }

    plugin_deconstructor
    {
    }
}
```

### The rules

**All four signatures are the ABI.** `emulator_plugin(...)` expands into the same registration
machinery scanner, prior and objective plugins use, and the egg looks up all four `plugin_main`
overloads *by signature* at startup. A missing overload causes an immediate fatal error:
*"Plugin interface requires the plugin_main function ... to be of the form ..."*.
The signatures are:

| Overload | When called |
|----------|-------------|
| `void (map_vector<double> x, y, sigs, unsigned short int &flag, int source)` | Every train message from GAMBIT (legacy) or from master (batch overload below). |
| `void (map_vector<double> x, y, sigs, unsigned short int &flag, int source, int n_rows)` | Batch of `n_rows` training points forwarded by the master (routing: master only). |
| `tuple<int,int,vec,vec,vec> (unsigned short int &flag, int source, map_vector<double> x, y, z)` | On the master egg rank for every GAMBIT message and on a timer (routing: master only). |
| `pair<vec,vec> (map_vector<double> x, unsigned short int &flag, int source)` | Every predict request from GAMBIT or forwarded by the master. |

**`int source` is the world rank of the sender.** For train and predict messages coming directly from
GAMBIT it is the GAMBIT rank; for a batch forwarded by the master it is the master egg rank. For the
master overload it is the GAMBIT rank that sent the original message (-1 on a timer tick).

**Exactly one rank per egg may set `RESULT`.** The egg sends a reply to the waiting GAMBIT rank if
and only if the plugin set the `RESULT` bit, so `in_flag.set_result(true)` is the plugin's
declaration of "I am the rank that answers." Set it on no rank and the requesting GAMBIT process
waits for its `timeout` and then takes the whole run down; set it on two ranks and the extra reply
sits in the MPI queue and is picked up as the answer to that rank's *next* prediction, silently
pairing every later request with a stale answer. Nothing checks for this.

**Return, don't refuse.** If the emulator cannot give a usable answer for a point, still return from
the answering rank with `set_result(true)`, and add `set_not_valid(true)`. GAMBIT then falls back to
the real calculation for that point. NaN/inf predictions are marked invalid automatically.

**`map_vector<double>` is a view, not a copy.** It is
`Eigen::Map<Eigen::Matrix<double, Dynamic, 1>>` pointing straight into the MPI receive buffer, which
is reused for the next message. Read it freely inside the call, but anything the plugin keeps across
calls must be copied into storage of its own. The return type `vector<double>` is a plain
`Eigen::Matrix<double, Dynamic, 1>` and is copied out normally.

**Settings and MPI.** `get_inifile_value<T>("key")` and `get_inifile_value<T>("key", default)` read
this capability's `Emulation:emulators:<capability>:` block, and `get_inifile_node()` gives the whole
block. `Gambit::Scanner::Plugins::plugin_info.scanComm()` is the egg's *own* communicator: rank 0
there means rank 0 of this capability's egg, not of `MPI_COMM_WORLD`. If your plugin needs an
external header or library to be present, declare it with `reqd_headers("NAME")` so the build can
report the plugin as unavailable instead of failing to compile.

### Building it

The emulator plugin build is written out per plugin in `ScannerBit/CMakeLists.txt` — there is no
glob. Copy the `#### libemulator_python.so ####` block, rename `python` to your plugin's name
throughout, drop the pybind11/PYTHONLIBS checks (or replace them with your own dependency checks),
and point the sources variable at your `.cpp`:

```cmake
set( emulator_plugin_sources_mine
                src/emulators/mine/mine.cpp
)
```

Then **re-run cmake**: `ScannerBit/scripts/scanner+_harvester.py` scans
`ScannerBit/src/emulators` for `emulator_plugin(...)`/`EMULATOR_PLUGIN(...)` at configure time and
generates the registration code, so a new plugin is invisible until it runs again.

```bash
cd build && cmake .. && make -j4 scanners
```

The result is `ScannerBit/lib/libemulator_mine.so`. Check it was picked up with
`./gambit scanners`, which lists emulator plugins alongside the scanners.

### Using it

Name it in the yaml exactly like any other emulator plugin — the `plugin:` key is what the egg
looks up when it loads the shared library for that capability:

```yaml
Emulation:
  use_emulator:
  - LogLike

  emulators:
    LogLike:
      plugin: mine
      train: true
      predict: true
      uncertainty:
        - 0.01
      timeout: 300
      length_scale: 1.0   # passed to get_inifile_value<double>("length_scale")
```

and launch it the same way:

```bash
mpirun -np 4 ./gambit -f yaml_files/emulator_test_likelihood.yaml : -np 2 ./egg -c LogLike
```

## Master routing (`routing: master`)

Set per capability under `Emulation: emulators: <capability>:`. Default `legacy` = old behaviour (gambit sends
every message to every egg rank, the plugin ignores what is not its job).

With `routing: master`:
* Gambit sends only to the master = egg rank 0 of the capability (the egg rank with the lowest world rank).
  `gambit.cpp` truncates `EmulatorMap::capabilities[cap].ranks` to that rank.
* The master calls the plugin's master `plugin_main` overload for each message, and on a timer
  (`master_tick_interval`, default 1 s) with an empty message (neither `flag.train` nor `flag.predict`; `source == -1`).
  It returns `(destination, n_rows, X, Y, Z)`; `destination` is the egg rank (0-based within this capability's egg), -1 = nothing.
  `n_rows == 0`: forward this predict request. `n_rows > 0`: send a batch of training points (row-major).
* The master forwards with `MPI_Isend` (tag 5) so it never blocks on a slow trainer. If more than
  `max_pending_batches` (default 100) batches are in flight, new batches are dropped (predict requests never are).
* The pygptreeo and rforest plugins keep their own queue of full batches (`max_queued_batches`, `max_in_flight_batches`,
  `release_order`) and return a batch from the master overload only when the trainer has finished enough of the
  previous ones; the trainer reports each finished batch to the master with a small mpi4py message on the plugin's
  own communicator (`mpi_comm`, tag 77). With that queue, a trainer that is too slow causes the OLDEST waiting
  batches to be dropped by the plugin, and egg's `max_pending_batches` (which drops the newest) never triggers.
  Without mpi4py the plugin falls back to sending every batch at once.
* A forwarded predict request carries the gambit rank; the egg rank that handles it calls the predict `plugin_main`
  with `in_flag.source()` = that gambit rank and replies directly to it (tag 4). The master sees no replies.
* A batch reaches the trainer's train `plugin_main` overload once: for Python plugins `flag.batch == True` and
  `flag.n_rows == n_rows`; for C++ plugins `in_flag.batch() == true` and `in_flag.n_rows() == n_rows`.
  x, y, z are flat, row-major. A message from GAMBIT in legacy mode has `in_flag.n_rows() == 1`.
* Wire format: forwarded messages are normal `feed_def` buffers with a 4th vector holding one number (gambit
  source rank, or row count) and, for batches, the `BATCH` flag (0x0020).
* Roles of the egg ranks (decided by the plugin): 1 egg rank does everything; 2 ranks: the master also
  predicts and rank 1 trains; 3 or more: the master only routes (so a burst of requests never waits for its own
  prediction), ranks 1..N-2 predict and the last rank trains (`master_predicts` overrides in the Python plugins).
* C++ plugins: implement the master overload to return routing decisions; implement the batch-train overload to
  process batches (see the skeleton above). Both must be declared even for legacy-only plugins.
* Not handled: points still in the master's cache or queue at shutdown are lost (see Shutdown below).
* Egg log has extra fields: `master_calls master_s forwarded batches_sent batch_points dropped_batches pending_sends`.

Example: `yaml_files/rosenbrock5d_gptreeo_master.yaml`.

### Reading the egg time counters

`idle_s`, `probe_s` etc. are measured with `MPI_Wtime()` around each part of the receive loop. An egg rank with
nothing to do spins through the loop (100 % of a core) at ~10^7-10^8 passes/s, and each pass reads the clock several
times (~18 ns per read on a typical machine), so in a spinning rank a large part of the wall time (typically 40 %)
falls between two timers and is in none of the counters: `elapsed_s` is much larger than the sum of the counters. This is
measurement overhead, not work (reproduced with a standalone Iprobe/Recv loop). To see the real work, use
`busy_s` (total time of the passes that handled a message, with its parts `probe_busy_s`, `recv_s`, `dispatch_s`,
`master_s`, `predict_s`, `reply_s`, `train_s`); the rest of `elapsed_s` is waiting.

## Shutdown

Egg keeps serving until every GAMBIT rank has said that it will send no more messages, and then empties its
message queue.

| Setting (per capability) | Default | Meaning |
|---|---|---|
| `shutdown_drain_seconds` | 60 | How long egg keeps training after the last GAMBIT rank is done. Training points still queued then are discarded and counted in the egg log (`discarded_points`). The GAMBIT ranks wait, idle, during this time. |

* A train call that is already running is not interrupted, and writing the model file comes on top.
* With `routing: master`, batches already sent to the trainer are drained. Points still in the master's cache
  and queue are not.
* Egg ignores `SIGINT`, `SIGTERM`, `SIGUSR1` and `SIGUSR2`, so that a warning signal before a time limit
  (for Slurm: `#SBATCH --signal=USR1@600`) reaches GAMBIT, which then shuts the job down.
* When the queue is empty, egg runs the functions that a Python plugin has registered with `atexit` (e.g. a last
  model save). GAMBIT never shuts the Python interpreter down, so egg calls them itself. They do not run if egg
  is killed.

