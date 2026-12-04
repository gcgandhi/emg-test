# emg-test

Throwaway deployment for integration testing `Svc::Emg`, built against the live `../fprime` working tree. It needs the
`emg-port` branch of fprime checked out next to it.

The deployment (`EmgTest`) has CdhCore, ComCcsds and DataProducts, `Svc::Emg`, a `Svc::ComSplitter` on the event stream, and a small
demo component. `demoSuite` has eleven tests, built as a shared object that EMG loads at run time. All of EMG's wiring is
the `connections Emg` block in `EmgTest/Top/topology.fpp`; deleting that block takes EMG out.

## The test control file

`EmgTest/test/int/test_control_file.txt` says which suites EMG runs and which of their tests: one line per suite, such as
`demoSuite all` or `demoSuite 1-3,5`, with `#` for comments. The run scripts copy it next to the built suites, as
`suite-build/<platform>/test_control_file.txt`, and start the app with `-f` pointing at that copy and `-s` at the suites.
Edit the file in the repository; a change to the copy is lost on the next run. The integration tests expect this
file's contents, eleven tests of `demoSuite`, so a different file will fail them.

## What the suite checks

`demoSuite` tests the demo component with a command, an event and a channel (tests 1 to 7), and shows the two parts of
EMG that read the system from the inside:

- **Private members** (test 8). `EmgDemo` names `EmgDemoSuiteAccess` as a friend, and the suite defines it, so the suite
  reads and sets the component's private counter. See section 4.1 of `fprime/Svc/Emg/docs/sdd.md`.
- **Data products** (tests 9 to 11). `WRITE_PRODUCT` makes the demo write a product through the DataProducts
  subtopology, and the suite checks the file under `DpCat/`: its header, its two records, its hash, an id never written,
  and the newest of two products.

The app takes `-l <directory>` for EMG's run logs. The run scripts pass `run-logs/<platform>`, and `test_run_log` reads
the file a run leaves there. EMG creates only the last directory of that path.

## Run on Linux (Docker)

```sh
./run-linux.sh           # build, run, test
./run-linux.sh --gui     # GDS web interface at http://127.0.0.1:5000, no tests, Ctrl-C to stop
```

Needs Docker Desktop running. This loads `demoSuite.so` with `dlopen` in the container, so it checks the Linux path.

### Linux on x86_64, on an Apple Silicon Mac

Docker runs x86_64 containers under emulation, which is slow but checks the x86_64 build. The build directories are named
for the OS and not the CPU, so use a **separate copy** of the project, or it overwrites the aarch64 build:

```sh
rsync -a --exclude .git --exclude 'build-fprime-*' --exclude build-linux --exclude build-artifacts \
    --exclude suite-build --exclude logs ./ ../emg-test-x86/
cd ../emg-test-x86
DOCKER_PLATFORM=linux/amd64 IMAGE=emg-test:linux-amd64 ./run-linux.sh
```

Keep the `build-*` pattern narrow as written: a plain `--exclude 'build-*'` also drops `EmgTest/suites/build-suites.sh`.
The first run compiles all of F Prime under emulation and takes a long time; later runs reuse it.

## Run natively on macOS

```sh
./run-native.sh
```

A full run takes about five minutes, because EMG waits 10 s between tests.

## Not covered

- Reset and resume: `resetRequest` is not connected to anything here, so this is covered by unit tests only.
- Linux x86_64: the Linux runs so far were aarch64.

## Reset and resume

`./run-reset-native.sh` (macOS) checks that a run resumes after a reset. `resetSuite` has three tests; the second asks EMG
for a reset. EMG's `resetRequest` port is connected to the demo, which ends the process with status 75, as a platform
would reset. The script starts the app again when it ends with that status. The app takes `-m <file>`: EMG's state is kept
in that file, mapped shared, so it is memory that survives the restart. `test_reset.py` then checks `ResumedAfterReset`
with `expected` true, no `UnexpectedReset`, and a run of two finished tests (test 2 never finishes). It runs only from
the script. `./run-reset-linux.sh` does the same in Docker, with the restart loop inside the container; it passes on
Linux aarch64 and has not been run on x86_64.
