# emg-test

Throwaway deployment for integration testing `Svc::Emg`, built against the live `../fprime` working tree. It needs the
`emg-port` branch of fprime checked out next to it.

The deployment (`EmgTest`) has CdhCore and ComCcsds, `Svc::Emg`, a `Svc::ComSplitter` on the event stream, and a small
demo component. `demoSuite` has seven tests, built as a shared object that EMG loads at run time. All of EMG's wiring is
the `connections Emg` block in `EmgTest/Top/topology.fpp`; deleting that block takes EMG out.

## Run on Linux (Docker)

```sh
./run-linux.sh           # build, run, test
./run-linux.sh --gui     # GDS web interface at http://127.0.0.1:5000, no tests, Ctrl-C to stop
```

Needs Docker Desktop running. This loads `demoSuite.so` with `dlopen` in the container, so it checks the Linux path.

## Run natively on macOS

```sh
./run-native.sh
```

A full run takes about five minutes, because EMG waits 10 s between tests.

## Not covered

- Reset and resume: `resetRequest` is not connected to anything here, so this is covered by unit tests only.
- Linux x86_64: the Linux runs so far were aarch64.
