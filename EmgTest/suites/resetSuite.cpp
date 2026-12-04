// ======================================================================
// \title  resetSuite.cpp
// \brief  An EMG test suite whose second test resets the system, to check that a run resumes after it
//
// Run by itself, with the state file and the restart loop of run-reset-native.sh: the demo ends the process when EMG
// asks for a reset, and the script starts it again. The third test runs in the new process.
// ======================================================================

#include <EmgTest/Demo/EmgDemo.hpp>
#include <Svc/Emg/Emg.hpp>
#include <Svc/Emg/EmgSuite.hpp>

namespace {

using EmgTest::EmgDemo;

constexpr FwOpcodeType DEMO_BASE = 0x10031000;
constexpr U32 WAIT_MS = 5000;

//! 1: before the reset, the demo takes a command
void beforeReset(Svc::Emg& emg) {
    EMG_SEND_CMD(emg, DEMO_BASE + EmgDemo::CMD_SET_COUNTER, Fw::CmdResponse::OK, WAIT_MS, static_cast<U32>(5));
}

//! 2: asks for the reset. The process ends inside the call, so nothing after it runs
void requestsReset(Svc::Emg& emg) {
    const bool sent = emg.requestReset(__LINE__);
    // Reached only if the platform did not reset
    EMG_EXPECT_TRUE(emg, !sent);
}

//! 3: after the reset, the run carried on with the next test, in a new process whose demo starts from zero
void afterReset(Svc::Emg& emg) {
    EMG_SEND_CMD(emg, DEMO_BASE + EmgDemo::CMD_SET_COUNTER, Fw::CmdResponse::OK, WAIT_MS, static_cast<U32>(9));
    EMG_VERIFY_EVENT_ARGS(emg, DEMO_BASE + EmgDemo::EVT_COUNTER_CHANGED, WAIT_MS, static_cast<U32>(9));
}

const Svc::EmgTestCase g_tests[] = {
    {1, "None", "the demo takes a command before the reset", beforeReset},
    {2, "REQ-EMG-031", "a test asks for a reset", requestsReset},
    {3, "REQ-EMG-022", "the run resumes at the next test", afterReset},
};

const Svc::EmgSuiteTable g_table = {Svc::EMG_SUITE_ABI_VERSION, g_tests, 3};

}  // namespace

extern "C" const Svc::EmgSuiteTable* resetSuite_emg_register() {
    return &g_table;
}
