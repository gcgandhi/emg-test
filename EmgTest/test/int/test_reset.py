"""EmgTest deployment integration test for resuming after a reset

Run only by run-reset-native.sh, which starts the app with a state file that survives a restart, the control file
test_control_reset.txt (suite resetSuite), and a loop that starts the app again when it exits with the reset status.

Covers: REQ-EMG-021, 022, 031.
"""

import os

import pytest

EMG = "Svc.Emg"

pytestmark = pytest.mark.skipif(
    os.environ.get("EMG_RESET_RUN") is None, reason="needs the restart loop of run-reset-native.sh"
)


def _emg(api, name):
    return api.get_mnemonic(EMG) + "." + name


def _args(event):
    return [arg.val for arg in event.get_args()]


def test_run_resumes_after_requested_reset(fprime_test_api):
    """A test requests a reset; the process restarts; the run resumes at the next test and the reset counts as expected"""
    api = fprime_test_api
    api.clear_histories()
    # Enabling auto-start starts the run on the next tick. The setting is in the persistent state, so the restarted app
    # starts again by itself, which is how the run is resumed.
    api.send_and_assert_command(_emg(api, "SET_AUTO_START"), ["ENABLED"], max_delay=10)
    # ResetRequested is not waited for: the process ends right after emitting it, and the event does not reach the
    # ground, as it would not on a real reset. The restarted app reports the reset instead.
    resumed = api.assert_event(_emg(api, "ResumedAfterReset"), timeout=120)
    assert _args(resumed) == [True], "the reset was declared by the test, so it is expected"
    finished = api.assert_event(_emg(api, "RunFinished"), timeout=120)
    tests, errors, stopped = _args(finished)
    # Test 2 never finished, so it is not counted; tests 1 and 3 are
    assert (tests, errors, stopped) == (2, 0, False)
    unexpected = [e for e in api.get_event_test_history() if e.get_template().get_name() == "UnexpectedReset"]
    assert unexpected == []
    # Without this the next start of the app would begin another run
    api.send_and_assert_command(_emg(api, "SET_AUTO_START"), ["DISABLED"], max_delay=10)
