"""EmgTest deployment integration tests for Svc.Emg

EMG is driven the way an operator drives it: START, STOP and SET_START_POINT as commands, and the result read from
the events and telemetry EMG reports. The test control file is test_control_file.txt, which names one suite,
demoSuite, built as a shared object and loaded by EMG while the deployment runs.

demoSuite has eleven tests (EmgTest/suites/demoSuite.cpp). Each checks the demo component through a command, an
event, or a channel, so a pass here means EMG sent a real command through the dispatcher, saw the event
EventManager sent through the splitter, and read the channel from TlmChan.

Covers: REQ-EMG-004, 006, 009, 012, 014, 015, 016, 017, 018, 019, 024, 027, 029, 036-044.

Not covered here: resuming after a reset (REQ-EMG-021, 022, 031). resetRequest is not connected to anything in this
deployment, so those are covered by the unit tests only.
"""

import glob
import os
import time

import pytest

EMG = "Svc.Emg"
# The number of tests in demoSuite, and so in a full run. Change it with the suite.
NUM_TESTS = 11
# Seconds EMG waits between tests (EmgCfg::WAIT_BETWEEN_TESTS_SEC) plus slack; a full run takes about this
WAIT_BETWEEN = 10
RUN_SECONDS = NUM_TESTS * WAIT_BETWEEN + 40


def _emg(api, name):
    return api.get_mnemonic(EMG) + "." + name


def _event_args(event):
    return [arg.val for arg in event.get_args()]


def _clear_and_start(api):
    api.clear_histories()
    api.send_and_assert_command(_emg(api, "START"), max_delay=10)


def _wait_for_finish(api, timeout=RUN_SECONDS):
    """Wait for the RunFinished event and return its arguments: tests, errors, stopped"""
    found = api.assert_event(_emg(api, "RunFinished"), timeout=timeout)
    return _event_args(found)


@pytest.fixture(autouse=True)
def _idle(fprime_test_api):
    """Every test starts with EMG not running: wait out a run left by an earlier test

    State is reported when it changes, so with the history cleared there may be no sample to read. In that case EMG has
    not changed state since, and it is not running a test.
    """
    api = fprime_test_api
    deadline = time.time() + RUN_SECONDS
    while time.time() < deadline:
        sample = api.get_telemetry_test_history().retrieve()
        states = [t for t in sample if t.get_template().get_name() == "State"]
        if not states or states[-1].get_val() in ("IDLE", "FINISHED"):
            api.clear_histories()
            return
        time.sleep(2)
    pytest.fail("EMG was still running before the test began")


def test_full_run(fprime_test_api):
    """Covers: REQ-EMG-014, 015, 016, 017: START runs every test in the control file, and reports the result"""
    api = fprime_test_api
    _clear_and_start(api)
    api.assert_event(_emg(api, "RunStarted"), timeout=10)
    tests, errors, stopped = _wait_for_finish(api)
    assert tests == NUM_TESTS, "every test of demoSuite should have run"
    assert errors == 0, "no check should fail against a healthy demo component"
    assert stopped is False


def test_every_test_reported(fprime_test_api):
    """Covers: REQ-EMG-015, 024: each test is announced and then reported as passed"""
    api = fprime_test_api
    _clear_and_start(api)
    _wait_for_finish(api)
    passed = [e for e in api.get_event_test_history() if e.get_template().get_name() == "TestPassed"]
    failed = [e for e in api.get_event_test_history() if e.get_template().get_name() == "TestFailed"]
    assert len(passed) == NUM_TESTS
    assert failed == []
    numbers = sorted(_event_args(e)[1] for e in passed)
    assert numbers == list(range(1, NUM_TESTS + 1))


def test_run_counts_in_telemetry(fprime_test_api):
    """Covers: REQ-EMG-024: the run's counts are reported as channels"""
    api = fprime_test_api
    _clear_and_start(api)
    _wait_for_finish(api)
    # The counts were written just before the run ended, so they are already in the history. The default search
    # starts at "NOW" and sees only what arrives later; start=None looks through what is already there.
    for channel, expected in (("TestsRun", NUM_TESTS), ("TestsPassed", NUM_TESTS), ("TestsFailed", 0), ("TotalErrors", 0)):
        sample = api.await_telemetry(_emg(api, channel), start=None, timeout=10)
        assert sample is not None, channel + " was never reported"
        assert sample.get_val() == expected, channel
    state = api.await_telemetry(_emg(api, "State"), value="FINISHED", start=None, timeout=10)
    assert state is not None, "the FINISHED state was never reported"


def test_events_reach_emg(fprime_test_api):
    """Covers: REQ-EMG-004, 006: EMG saw the demo's events, through the splitter, while still passing them on"""
    api = fprime_test_api
    api.clear_histories()
    # Test 1 of the suite sets the counter; the ground must still see the event the splitter also sent to EMG
    api.send_and_assert_command(_emg(api, "SET_START_POINT"), [1, 1], max_delay=10)
    api.send_and_assert_command(_emg(api, "START"), max_delay=10)
    api.assert_event(api.get_mnemonic("EmgTest.EmgDemo") + ".CounterChanged", timeout=30)
    tests, errors, _ = _wait_for_finish(api)
    assert errors == 0


def test_stop_ends_run_early(fprime_test_api):
    """Covers: REQ-EMG-018: STOP ends the run after the test in progress"""
    api = fprime_test_api
    api.clear_histories()
    api.send_and_assert_command(_emg(api, "SET_START_POINT"), [1, 1], max_delay=10)
    api.send_and_assert_command(_emg(api, "START"), max_delay=10)
    api.assert_event(_emg(api, "TestStarted"), timeout=30)
    api.send_and_assert_command(_emg(api, "STOP"), max_delay=10)
    tests, errors, stopped = _wait_for_finish(api, timeout=60)
    assert stopped is True
    assert tests < NUM_TESTS


def test_start_point(fprime_test_api):
    """Covers: REQ-EMG-019: a run begins where SET_START_POINT put it"""
    api = fprime_test_api
    api.clear_histories()
    api.send_and_assert_command(_emg(api, "SET_START_POINT"), [1, 6], max_delay=10)
    api.send_and_assert_command(_emg(api, "START"), max_delay=10)
    started = api.assert_event(_emg(api, "RunStarted"), timeout=10)
    assert _event_args(started) == [1, 6]
    tests, errors, _ = _wait_for_finish(api)
    assert tests == NUM_TESTS - 5, "tests 6 to the end are all that remain"
    assert errors == 0


def test_start_refused_while_running(fprime_test_api):
    """Covers: REQ-EMG-017: START is refused while a run is under way"""
    api = fprime_test_api
    api.clear_histories()
    api.send_and_assert_command(_emg(api, "SET_START_POINT"), [1, 1], max_delay=10)
    api.send_and_assert_command(_emg(api, "START"), max_delay=10)
    api.assert_event(_emg(api, "TestStarted"), timeout=30)
    api.send_command(_emg(api, "START"))
    api.assert_event(_emg(api, "CommandIgnored"), timeout=10)
    api.send_and_assert_command(_emg(api, "STOP"), max_delay=10)
    _wait_for_finish(api, timeout=60)


# Where the run scripts told the app to write run logs; the app and the test share the file system
LOG_DIR = os.environ.get("EMG_LOG_DIR")


def test_data_product_checks(fprime_test_api):
    """Covers: REQ-EMG-036 to 039: tests 9 to 11 make the demo write data products and check them on disk

    Test 9 reads a product's header, its two records in order and its hash. Test 10 shows an id never written is
    absent. Test 11 shows the product at or after a time is chosen over an older one. They run against the product
    files the DataProducts subtopology really wrote, so EMG's reading of the format is checked against its writer.
    """
    api = fprime_test_api
    api.clear_histories()
    api.send_and_assert_command(_emg(api, "SET_START_POINT"), [1, 9], max_delay=10)
    api.send_and_assert_command(_emg(api, "START"), max_delay=10)
    tests, errors, _ = _wait_for_finish(api)
    assert tests == 3
    assert errors == 0
    failed = [e for e in api.get_event_test_history() if e.get_template().get_name() == "DpCheckFailed"]
    assert failed == [], "no data product check should fail: " + str([_event_args(e) for e in failed])
    written = [e for e in api.get_event_test_history() if e.get_template().get_name() == "ProductWritten"]
    assert len(written) == 3, "tests 9 and 11 write three products between them"


@pytest.mark.skipif(LOG_DIR is None, reason="EMG_LOG_DIR names the directory the app writes run logs to")
def test_run_log(fprime_test_api):
    """Covers: REQ-EMG-040, 041, 043: with SET_LOG_ENABLED a run leaves a log file of its results"""
    api = fprime_test_api
    api.clear_histories()
    before = set(glob.glob(os.path.join(LOG_DIR, "emg_*.log")))
    api.send_and_assert_command(_emg(api, "SET_VERBOSITY"), [1], max_delay=10)
    api.send_and_assert_command(_emg(api, "SET_LOG_ENABLED"), ["ENABLED"], max_delay=10)
    api.assert_event(_emg(api, "LogEnabledSet"), timeout=10)
    api.send_and_assert_command(_emg(api, "SET_START_POINT"), [1, 4], max_delay=10)
    api.send_and_assert_command(_emg(api, "START"), max_delay=10)
    tests, errors, _ = _wait_for_finish(api)
    api.send_and_assert_command(_emg(api, "SET_LOG_ENABLED"), ["DISABLED"], max_delay=10)
    assert errors == 0
    new = sorted(set(glob.glob(os.path.join(LOG_DIR, "emg_*.log"))) - before)
    assert len(new) == 1, "the run should have made one log file, got " + str(new)
    with open(new[0]) as handle:
        text = handle.read()
    assert " run started at control file line 1, test 4\n" in text
    assert " suite demoSuite started: line 1, 11 tests\n" in text
    for number in range(4, 12):
        assert " test passed: suite line 1, test %d, " % number in text, "test %d is not in the log" % number
    assert " suite demoSuite result: %d run, 0 failed\n" % tests in text
    assert " run finished: %d tests, 0 failed checks\n" % tests in text
    # Every line starts with the time the way EMG writes it
    for line in text.splitlines():
        stamp = line.split(" ", 1)[0]
        seconds, _, micros = stamp.partition(".")
        assert seconds.isdigit() and len(micros) == 6 and micros.isdigit(), "bad timestamp in: " + line
