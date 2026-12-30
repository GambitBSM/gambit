import emulator_plugin as eplug
import numpy as np
import os
import csv
import time
import collections
import pickle
import atexit

try:
    import joblib      # only needed to read model files written before the plugin used pickle
    from sklearn.ensemble import RandomForestRegressor, ExtraTreesRegressor
except ImportError:
    __error__ = "scikit-learn or joblib not installed"


class RandomForestEmulator(eplug.emulator):
    """
Random forest emulator. The prediction is the mean over the trees and the
uncertainty is the standard deviation of the individual tree predictions.

The trainer collects all training points, refits the forest every
`refit_every` new points and writes it to a pickle file. The predictors reload
the file whenever it has changed. With the default routing (legacy) egg rank 1
trains and rank 0 predicts; with `routing: master` see below. Tree spread is not a calibrated
error, and a forest cannot extrapolate, so predictions far from the training
data are flat with a possibly small spread. Use `min_train_points` and
`validation_fraction` to guard against this.

YAML options:
    model_filename: Name of the pickle file the model is stored in. It is
        written under a temporary name and renamed into place, so a reader never
        sees a partial file. Files written by earlier versions (joblib) can
        still be read. Defaults to 'rforest_model.pkl'.
    release_before_load: (predictors) Drop the old forest BEFORE the new one is
        loaded, so that a rank holds one forest instead of two while loading.
        The price: if the load fails (a file that is unreadable or incomplete),
        the rank has no forest. The load is then retried once at once, and if
        that fails too, again at every request; those requests are answered as
        not valid, so the real calculation is used. Defaults to false, where a
        failed load keeps the old forest and is retried at the next request.
    save_interval: Minimum time in seconds between two writes of the model file
        (default 0 = write after every refit). A write that is due earlier is
        postponed and done by the first batch after the interval has passed,
        or at shutdown. The predictors then keep the older forest meanwhile.
    pre_trained: Boolean option to load a pre-trained model (and its data).
    pre_trained_path: Path of the model to load. Defaults to the model file.
    n_estimators: Number of trees. Default 200.
    min_samples_leaf: Minimum samples per leaf. Default 1.
    max_features: Fraction of features tried per split (float in (0,1]) or
        'sqrt'/'log2'. Default 1.0.
    extra_trees: Use ExtraTreesRegressor (smoother, randomised splits) instead
        of RandomForestRegressor. Default false.
    n_jobs: Number of threads used for fitting and predicting. Default 1.
    refit_every: Refit after this many new training points. Default 10.
    min_train_points: Real calculation is forced until this many points have
        been seen. Default 100.
    validation_fraction: Fraction of requests, after min_train_points, for which
        the real calculation is forced. Default 0.05.
    log_target: Train on log(y); the returned uncertainty is then the relative
        uncertainty. Default false.
    log_emulator_data: If True, writes emu_predictions.csv (rank 0) and
        emu_training.csv (rank 1) to the output path, in the same layout as the
        GPTreeO plugin. Default false.
    seed: Random seed for the forest and the validation draws. Default 12345.
    routing: 'legacy' (default) or 'master'. With 'master' (set under
        Emulation, like the plugin options), gambit sends every message to egg
        rank 0, the master, and the plugin's master() decides where it goes:
        predict requests are forwarded to a predictor, which replies to the
        gambit rank directly; training points are collected in a cache on the
        master and sent to the trainer in batches. Roles by number of egg
        ranks: 1 rank: it does everything. 2 ranks: the master also predicts
        and rank 1 trains. 3 or more ranks: the master only routes, ranks
        1..N-2 predict and the last rank trains.
    master_predicts: (routing: master) Whether the master also predicts.
        Defaults to true for up to 2 egg ranks and false for 3 or more.
    n_predictors: (routing: master) Number of predictor ranks. Default: all
        ranks but the trainer (and the master, if it is dedicated).
    train_batch_size: (routing: master) Training points collected on the master
        before they are sent to the trainer as one batch. Default 20.
    max_cache_age_seconds: (routing: master) Send the cache to the trainer after
        this long even if it is not full. Default 10.
    idle_flush_seconds: (routing: master) Send the cache also when no training
        point has arrived for this long. 0 (default) = off.
    max_queued_batches, max_in_flight_batches, release_order: (routing: master)
        Full batches wait in a queue on the master and are released to the
        trainer only while fewer than max_in_flight_batches (default 2) are
        unfinished. If more than max_queued_batches (default 20) wait, the
        oldest is dropped. release_order: 'newest' (default) or 'oldest'.
    predict_routing: (routing: master) 'round_robin' (default) or 'source'
        (gambit rank % number of predictors).
    master_status_interval: (routing: master) Seconds between queue status
        lines printed by the master. Default 60, 0 = off.
    """

    __version__ = "1.1.0"

    _ACK_TAG = 77    # trainer -> master: a batch has been processed (same tag as pygptreeo)

    def __init__(self, **kwargs):
        super().__init__()

        output_path = kwargs['default_output_path']
        model_filename = kwargs.get('model_filename', 'rforest_model.pkl')
        self.model_filename = os.path.join(output_path, model_filename)
        self.verbose = kwargs.get('verbose', False)
        self.save_interval = float(kwargs.get('save_interval', 0.0))
        if self.save_interval < 0:
            raise ValueError("save_interval must be >= 0")
        self.release_before_load = bool(kwargs.get('release_before_load', False))
        self._save_pending = False       # a write is due but was postponed by save_interval
        self._last_save_time = time.monotonic()

        self.log_target = kwargs.get('log_target', False)
        self.refit_every = int(kwargs.get('refit_every', 10))
        self.min_train_points = int(kwargs.get('min_train_points', 100))
        self.validation_fraction = float(kwargs.get('validation_fraction', 0.05))
        seed = int(kwargs.get('seed', 12345))
        self._rng = np.random.default_rng(seed)

        max_features = kwargs.get('max_features', 1.0)
        forest_cls = ExtraTreesRegressor if kwargs.get('extra_trees', False) else RandomForestRegressor
        self._forest_kwargs = dict(n_estimators=int(kwargs.get('n_estimators', 200)),
                                   min_samples_leaf=int(kwargs.get('min_samples_leaf', 1)),
                                   max_features=max_features,
                                   n_jobs=int(kwargs.get('n_jobs', 1)),
                                   random_state=seed)
        self._forest_cls = forest_cls

        # Roles of the egg ranks
        self.master_mode = kwargs.get('routing', 'legacy') == 'master'
        n = self.mpi_size
        if self.master_mode:
            # Rank 0 is the master. With 1 egg rank it does everything; with 2 it also predicts; with 3 or
            # more it only routes. The last rank trains, the ranks in between predict.
            master_predicts = bool(kwargs.get('master_predicts', n <= 2))
            if n == 1:
                self.predictor_ranks, self.trainer_rank = [0], 0
            else:
                first = 0 if master_predicts else 1
                n_pred = int(kwargs.get('n_predictors', 0))
                if n_pred <= 0:
                    n_pred = n - 1 - first
                if n_pred < 1 or first + n_pred > n - 1:
                    raise ValueError(f"routing: master with {n} egg ranks"
                                     f"{'' if master_predicts else ' and a dedicated master'} cannot have "
                                     f"n_predictors = {n_pred} (ranks {first}..{first + n_pred - 1} predict, "
                                     f"rank {first + n_pred} trains).")
                self.predictor_ranks = list(range(first, first + n_pred))
                self.trainer_rank = first + n_pred
        elif n == 1:
            self.predictor_ranks, self.trainer_rank = [0], 0
        else:
            self.predictor_ranks, self.trainer_rank = [0], 1
        self.n_predictors = len(self.predictor_ranks)
        self.is_predictor = self.mpi_rank in self.predictor_ranks
        self.is_trainer = self.mpi_rank == self.trainer_rank
        # Differ per predictor so that they do not all validate the same requests
        self._rng = np.random.default_rng(seed + int(self.mpi_rank))

        # Master side: cache of training points, batch queue and predict routing state
        self.train_batch_size = max(1, int(kwargs.get('train_batch_size', 20)))
        self.max_cache_age = float(kwargs.get('max_cache_age_seconds', 10))
        self.idle_flush = float(kwargs.get('idle_flush_seconds', 0.0))
        self.max_queued_batches = max(1, int(kwargs.get('max_queued_batches', 20)))
        self.max_in_flight_batches = max(1, int(kwargs.get('max_in_flight_batches', 2)))
        self.release_order = kwargs.get('release_order', 'newest')
        self.predict_routing = kwargs.get('predict_routing', 'round_robin')
        self.master_status_interval = float(kwargs.get('master_status_interval', 60))
        if self.idle_flush < 0:
            raise ValueError("idle_flush_seconds must be >= 0")
        if self.release_order not in ('newest', 'oldest'):
            raise ValueError(f"Unknown release_order '{self.release_order}'. Use 'newest' or 'oldest'.")
        if self.predict_routing not in ('round_robin', 'source'):
            raise ValueError(f"Unknown predict_routing '{self.predict_routing}'. Use 'round_robin' or 'source'.")
        self._cache_x, self._cache_y, self._cache_z = [], [], []
        self._cache_t0 = None
        self._last_train_time = time.time()
        self._next_predictor_idx = 0
        self._queue = collections.deque()
        self._in_flight = 0
        self._n_released = 0
        self._n_dropped_queued = 0
        self._n_batches_sent = 0
        self._last_status = time.time()
        self._comm = None
        self._ack_reqs = []
        if self.master_mode and n > 1:
            try:
                import mpi4py
                mpi4py.rc.initialize = False   # MPI is already initialised by egg
                mpi4py.rc.finalize = False     # and is finalised by egg
                from mpi4py import MPI
                if not MPI.Is_initialized():
                    raise RuntimeError("MPI is not initialised in this process")
                self._MPI = MPI
                self._comm = MPI.Comm.f2py(self.mpi_comm)
            except Exception as e:
                self._comm = None
                print(f"[rforest] WARNING: could not set up mpi4py on the plugin communicator ({e!r}). "
                      f"Batches are sent to the trainer without throttling and none are dropped by the plugin; "
                      f"egg's max_pending_batches is the only limit.", flush=True)

        # State saved to disk: the forest (None until fitted) and all training data
        self.state = {'forest': None, 'X': [], 'Y': [], 'n_seen': 0}

        # Predictors load a pre-trained model themselves: they otherwise only see the trainer's copy if the
        # model file changes after they have started.
        pre_trained = kwargs.get('pre_trained', False)
        if pre_trained and (self.is_trainer or self.is_predictor):
            path = kwargs.get('pre_trained_path', self.model_filename)
            if not os.path.exists(path):
                raise FileNotFoundError(f"pre_trained is true, but there is no model file {path}")
            print(f"Loading pre-trained random forest from {path}...", flush=True)
            self.state = self._load(path)

        if self.is_trainer:
            if not pre_trained:
                print("Initializing random forest emulator and saving initial model...")
            self._save()
            self._last_save_time = time.monotonic()
            atexit.register(self._save_if_pending)

        self.last_mtime = os.path.getmtime(self.model_filename) if os.path.exists(self.model_filename) else time.time()
        self._since_fit = 0

        self.training_enabled = kwargs.get('train', True)
        self.prediction_enabled = kwargs.get('predict', True)
        self.n_train = 0
        self.n_pred = 0

        self.logging_enabled = kwargs.get('log_emulator_data', False)
        self._pred_csv = self._train_csv = None
        if self.logging_enabled:
            if self.is_predictor:
                pred_name = 'emu_predictions.csv' if self.n_predictors <= 1 else f'emu_predictions_rank{self.mpi_rank}.csv'
                self._pred_csv = open(os.path.join(output_path, pred_name), 'w', newline='')
                self._pred_writer = csv.writer(self._pred_csv)
                self._pred_header_written = False
            if self.is_trainer:
                self._train_csv = open(os.path.join(output_path, 'emu_training.csv'), 'w', newline='')
                self._train_writer = csv.writer(self._train_csv)
                self._train_header_written = False

    def _save(self):
        tmp = self.model_filename + '.tmp'
        with open(tmp, 'wb') as f:
            pickle.dump(self.state, f, protocol=pickle.HIGHEST_PROTOCOL)
        os.replace(tmp, self.model_filename)

    @staticmethod
    def _load(path):
        """Read a model file written by _save. A file from before the plugin used pickle (joblib) is
        read with joblib."""
        try:
            with open(path, 'rb') as f:
                return pickle.load(f)
        except Exception as e:
            try:
                return joblib.load(path)
            except Exception:
                raise e

    @staticmethod
    def _empty_state():
        return {'forest': None, 'X': [], 'Y': [], 'n_seen': 0}

    def _load_checked(self):
        """Read the model file and check that it holds what a model file should."""
        state = self._load(self.model_filename)
        if not isinstance(state, dict) or not {'forest', 'n_seen'} <= state.keys():
            raise ValueError("model file does not contain a forest state")
        return state

    def _reload_model(self):
        """Replace self.state by the one in the model file. With release_before_load the old forest is
        dropped first (a forest has no reference loops, so reference counting frees it at once), and a
        failed load is retried once at once. Raises if the load fails."""
        if not self.release_before_load:
            self.state = self._load_checked()
            return
        self.state = self._empty_state()
        try:
            self.state = self._load_checked()
        except Exception as e:
            print(f"[rforest] reload failed with no forest in place ({e!r}); trying once more", flush=True)
            self.state = self._load_checked()

    def _save_if_pending(self):
        """At shutdown: write the model if a write was postponed by save_interval."""
        if self._save_pending:
            try:
                self._save()
                self._save_pending = False
            except Exception as e:
                print(f"[rforest] could not write the final model file: {e}", flush=True)

    def _fit(self):
        X = np.array(self.state['X'])
        Y = np.array(self.state['Y'])
        forest = self._forest_cls(**self._forest_kwargs)
        forest.fit(X, Y if Y.shape[1] > 1 else Y.ravel())
        self.state['forest'] = forest

    def train(self, x, y, z, flag):
        if not self.training_enabled:
            return
        if not self.is_trainer:
            return

        # A message from gambit is one point; a batch from the master has flag.n_rows rows.
        n_rows = int(flag.n_rows)
        try:
            return self._train_batch(x, y, n_rows)
        finally:
            # always report the batch as done, also after an error, so that the master keeps sending
            if self.master_mode and flag.batch:
                self._send_ack()

    def _train_batch(self, x, y, n_rows):
        # Copies, not views: GAMBIT's arrays wrap C++ memory released after this call
        x = np.array(x, dtype=float).reshape(n_rows, -1)
        y = np.array(y, dtype=float).reshape(n_rows, -1)

        for i in range(n_rows):
            xi, yi = x[i].copy(), y[i].copy()
            self.n_train += 1
            if self.verbose:
                print(f"[rforest] train #{self.n_train}: x={xi} y={yi}", flush=True)

            if self.log_target:
                if np.any(yi <= 0):
                    print(f"[rforest] training point skipped: log_target needs y > 0, got {yi}", flush=True)
                    continue
                yi = np.log(yi)

            if self._train_csv is not None:
                if not self._train_header_written:
                    self._train_writer.writerow(['t'] + [f'x_{k}' for k in range(len(xi))]
                                                + [f'y_{k}' for k in range(len(yi))])
                    self._train_header_written = True
                self._train_writer.writerow([time.time()] + list(xi) + list(yi))

            self.state['X'].append(xi)
            self.state['Y'].append(yi)
            self.state['n_seen'] += 1
            self._since_fit += 1

        if self._train_csv is not None:
            self._train_csv.flush()

        # Refit and publish once per batch, not once per point
        if self.state['X'] and (self.state['forest'] is None or self._since_fit >= self.refit_every):
            t0 = time.time()
            first_fit = self.state['forest'] is None
            self._fit()
            self._since_fit = 0
            self._save_pending = True
            if self.verbose:
                print(f"[rforest] refit on {self.state['n_seen']} points in {time.time() - t0:.2f}s", flush=True)
            if first_fit:
                self._last_save_time = -float('inf')    # predictors have no forest yet: do not postpone

        # Publish the model to the predictors, at most once per save_interval. A postponed write stays
        # pending and the next batch picks it up.
        if self._save_pending and time.monotonic() - self._last_save_time >= self.save_interval:
            self._save()
            self._save_pending = False
            self._last_save_time = time.monotonic()

        return self.validation_fraction

    # ---- master (routing: master) -------------------------------------------------------------

    def master(self, x, y, z, flag):
        """Master rank only (routing: master). Called by egg for every message from gambit and on a timer
        with neither flag.train nor flag.predict set. Returns (destination, n_rows, X, Y, Z):
        destination is an egg rank (-1: send nothing); n_rows == 0 means 'forward this predict request
        to destination', n_rows > 0 means 'send these n_rows training points (row-major) to destination'."""
        none = np.zeros(0)
        if flag.predict:
            return (self._pick_predictor(flag.source), 0, none, none, none)

        now = time.time()
        is_tick = not flag.train
        train_gap = 0.0
        if flag.train:
            train_gap = now - self._last_train_time
            self._last_train_time = now
        if flag.train and self.training_enabled:
            # copies: the arrays wrap C++ memory that is released after this call
            self._cache_x.append(np.array(x, dtype=float).reshape(-1))
            self._cache_y.append(np.array(y, dtype=float).reshape(-1))
            self._cache_z.append(np.array(z, dtype=float).reshape(-1))
            if self._cache_t0 is None:
                self._cache_t0 = now

        # 1. cache -> batch -> queue
        n = len(self._cache_x)
        quiet = (now - self._last_train_time) if is_tick else train_gap
        idle_due = bool(n and self.idle_flush > 0 and quiet >= self.idle_flush)
        if n and (n >= self.train_batch_size or now - self._cache_t0 >= self.max_cache_age or idle_due):
            X, Y, Z = np.concatenate(self._cache_x), np.concatenate(self._cache_y), np.concatenate(self._cache_z)
            self._cache_x, self._cache_y, self._cache_z = [], [], []
            self._cache_t0 = None
            self._queue.append((n, X, Y, Z))
            while len(self._queue) > self.max_queued_batches:
                dropped = self._queue.popleft()     # the oldest waiting batch is the least relevant one
                self._n_dropped_queued += 1
                if self._n_dropped_queued == 1 or self._n_dropped_queued % 50 == 0:
                    print(f"[rforest] master: trainer is behind, dropped the oldest queued batch of {dropped[0]} points "
                          f"({self._n_dropped_queued} dropped so far)", flush=True)

        # 2. batches the trainer has finished
        self._collect_acks()

        # 3. release one batch if the trainer has room (no throttling if there is no plugin communicator)
        out = (-1, 0, none, none, none)
        if self._queue and (self._comm is None or self._in_flight < self.max_in_flight_batches):
            n, X, Y, Z = self._queue.pop() if self.release_order == 'newest' else self._queue.popleft()
            self._in_flight += 1
            self._n_released += 1
            self._n_batches_sent += 1
            if self.verbose:
                print(f"[rforest] master: sending batch #{self._n_batches_sent} of {n} points to rank {self.trainer_rank}", flush=True)
            out = (self.trainer_rank, n, X, Y, Z)

        if self.master_status_interval > 0 and now - self._last_status >= self.master_status_interval:
            self._last_status = now
            print(f"[rforest] master: queued batches {len(self._queue)}, in flight {self._in_flight}, "
                  f"released {self._n_released}, dropped {self._n_dropped_queued}", flush=True)
        return out

    def _pick_predictor(self, source):
        preds = self.predictor_ranks
        if self.predict_routing == 'source':
            return preds[int(source) % len(preds)]
        self._next_predictor_idx = (self._next_predictor_idx + 1) % len(preds)
        return preds[self._next_predictor_idx]

    def _collect_acks(self):
        """Master: count the batches the trainer has reported as finished (non-blocking)."""
        if self._comm is None:
            self._in_flight = 0
            return
        MPI = self._MPI
        buf = np.zeros(1, dtype='i')
        while self._comm.Iprobe(source=self.trainer_rank, tag=self._ACK_TAG):
            self._comm.Recv([buf, MPI.INT], source=self.trainer_rank, tag=self._ACK_TAG)
            self._in_flight = max(0, self._in_flight - 1)

    def _send_ack(self):
        """Trainer: tell the master that a batch has been processed."""
        if self._comm is None:
            return
        MPI = self._MPI
        self._ack_reqs = [r for r in self._ack_reqs if not r[0].Test()]
        buf = np.ones(1, dtype='i')
        self._ack_reqs.append((self._comm.Isend([buf, MPI.INT], dest=0, tag=self._ACK_TAG), buf))

    def predict(self, x, flag):
        # the master has already picked this rank (routing: master); otherwise only rank 0 answers
        if not self.is_predictor:
            return (np.array([None]), np.array([None]))

        flag.result = True
        if not self.prediction_enabled:
            # GAMBIT waits for a reply also when prediction is off: answer 'not valid'
            flag.not_valid = True
            return (np.zeros(0), np.zeros(0))
        self.n_pred += 1

        # Reload the model if the trainer has written a newer one. A rank that trains (one egg rank) holds
        # the newest state itself, and must not replace it by the older file.
        if not self.is_trainer and os.path.exists(self.model_filename):
            try:
                mtime = os.path.getmtime(self.model_filename)
                if mtime != self.last_mtime:
                    self._reload_model()
                    self.last_mtime = mtime
            except Exception as e:
                # The file can be unreadable, or be replaced while it is read. last_mtime is not updated, so
                # the next request tries again. Without release_before_load the old forest is still in place;
                # with it the rank has none until a load works, and answers as not valid meanwhile.
                print(f"[rforest] could not reload model file: {e!r}"
                      f"{' (no forest in place, requests are answered as not valid)' if self.state['forest'] is None else ''}",
                      flush=True)

        x = np.array(x, dtype=float).reshape(-1)
        forest = self.state['forest']
        n_seen = self.state['n_seen']

        if forest is None:
            flag.not_valid = True
            return (np.array([0.0]), np.array([np.inf]))

        per_tree = np.array([t.predict(x.reshape(1, -1)) for t in forest.estimators_])
        per_tree = per_tree.reshape(len(forest.estimators_), -1)
        y_pred = per_tree.mean(axis=0)
        y_std = per_tree.std(axis=0)
        if self.log_target:
            # y_std stays the log-space sigma, i.e. the relative uncertainty
            y_pred = np.exp(y_pred)

        # Force the real calculation while the model is young, and for a random
        # validation fraction of the requests thereafter
        forced = 0
        if n_seen < self.min_train_points:
            forced = 1
        elif self.validation_fraction > 0 and self._rng.random() < self.validation_fraction:
            forced = 2
        if forced:
            flag.not_valid = True

        if self._pred_csv is not None:
            if not self._pred_header_written:
                self._pred_writer.writerow(['t', 'forced'] + [f'x_{i}' for i in range(len(x))]
                                           + [f'y_pred_{i}' for i in range(len(y_pred))]
                                           + [f'y_std_{i}' for i in range(len(y_std))] + ['n_points_model'])
                self._pred_header_written = True
            self._pred_writer.writerow([time.time(), forced] + list(x) + list(y_pred) + list(y_std) + [n_seen])
            self._pred_csv.flush()

        if self.verbose:
            print(f"[rforest] predict #{self.n_pred}: x={x} y={y_pred} sigma={y_std}", flush=True)

        return (y_pred, y_std)


__plugins__ = {"rforest": RandomForestEmulator}
