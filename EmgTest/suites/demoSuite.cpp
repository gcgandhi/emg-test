// ======================================================================
// \title  demoSuite.cpp
// \brief  An EMG test suite for EmgTest::EmgDemo, built as a shared object and loaded by EMG at run time
//
// It checks all three ways a test sees a component: send a command, watch the event it causes, read the channel it
// updates. The ids come from the component's own generated header, so a change to the model is followed here.
// ======================================================================

#include <EmgTest/Demo/EmgDemo.hpp>
#include <Svc/Emg/Emg.hpp>
#include <Svc/Emg/EmgSuite.hpp>

namespace {

using EmgTest::EmgDemo;

// The demo's id base, from the deployment's instances.fpp
constexpr FwOpcodeType DEMO_BASE = 0x10031000;
constexpr U32 WAIT_MS = 5000;

//! Serialize a U32 the way the event's argument is serialized, to compare with what EventManager sent
void put(U8* out, U32 value) {
    out[0] = static_cast<U8>(value >> 24);
    out[1] = static_cast<U8>(value >> 16);
    out[2] = static_cast<U8>(value >> 8);
    out[3] = static_cast<U8>(value);
}

//! 1: SET_COUNTER is accepted, reported as an event with its value, and shown on the channel
void setCounter(Svc::Emg& emg) {
    const U32 value = 42;
    emg.sendCmd(DEMO_BASE + EmgDemo::CMD_SET_COUNTER, Fw::CmdResponse::OK, WAIT_MS, __LINE__, value);
    U8 expected[4];
    put(expected, value);
    emg.verifyEvent(DEMO_BASE + EmgDemo::EVT_COUNTER_CHANGED, expected, sizeof(expected), WAIT_MS, __LINE__);
    emg.verifyTlm<U32>(DEMO_BASE + EmgDemo::CHAN_COUNTER, value, WAIT_MS, __LINE__);
}

//! 2: ADD_TO_COUNTER adds to what is there
void addToCounter(Svc::Emg& emg) {
    emg.sendCmd(DEMO_BASE + EmgDemo::CMD_SET_COUNTER, Fw::CmdResponse::OK, WAIT_MS, __LINE__, static_cast<U32>(10));
    emg.sendCmd(DEMO_BASE + EmgDemo::CMD_ADD_TO_COUNTER, Fw::CmdResponse::OK, WAIT_MS, __LINE__, static_cast<U32>(5));
    emg.verifyTlm<U32>(DEMO_BASE + EmgDemo::CHAN_COUNTER, 15U, WAIT_MS, __LINE__);
}

//! 3: a total above the limit is refused, and the counter does not change
void addPastLimitRefused(Svc::Emg& emg) {
    emg.sendCmd(DEMO_BASE + EmgDemo::CMD_SET_COUNTER, Fw::CmdResponse::OK, WAIT_MS, __LINE__,
                static_cast<U32>(EmgDemo::LIMIT));
    // The command is refused with the response a test expects of a bad command
    emg.sendCmd(DEMO_BASE + EmgDemo::CMD_ADD_TO_COUNTER, Fw::CmdResponse::VALIDATION_ERROR, WAIT_MS, __LINE__,
                static_cast<U32>(1));
    emg.verifyEvent(DEMO_BASE + EmgDemo::EVT_ADD_REFUSED, nullptr, 0, WAIT_MS, __LINE__);
    emg.verifyTlm<U32>(DEMO_BASE + EmgDemo::CHAN_COUNTER, EmgDemo::LIMIT, WAIT_MS, __LINE__);
}

//! 4: a command that fails is seen to fail
void alwaysFails(Svc::Emg& emg) {
    emg.sendCmd(DEMO_BASE + EmgDemo::CMD_ALWAYS_FAILS, Fw::CmdResponse::EXECUTION_ERROR, WAIT_MS, __LINE__);
}

//! 5: the signed channel follows the counter
void negatedChannel(Svc::Emg& emg) {
    emg.sendCmd(DEMO_BASE + EmgDemo::CMD_SET_COUNTER, Fw::CmdResponse::OK, WAIT_MS, __LINE__, static_cast<U32>(7));
    emg.verifyTlm<I32>(DEMO_BASE + EmgDemo::CHAN_NEGATED, -7, WAIT_MS, __LINE__);
    // The same bytes are not an F64, so asking for one fails: this check is expected to pass only because the
    // wrong-size read is caught. It is checked in the integration tests by the failure count, not here.
}

//! 6: an event that nothing causes does not arrive
void noSuchEvent(Svc::Emg& emg) {
    emg.verifyEventAbsent(DEMO_BASE + EmgDemo::EVT_ADD_REFUSED, 500, __LINE__);
}

//! 7: the tick channel counts up while a test waits
void ticksAdvance(Svc::Emg& emg) {
    U32 first = 0;
    emg.getTlm<U32>(DEMO_BASE + EmgDemo::CHAN_TICKS, first, __LINE__);
    // Two seconds later the channel has moved on
    emg.verifyTlmMasked<U32>(DEMO_BASE + EmgDemo::CHAN_TICKS, 0U, 0U, 100, __LINE__);
    emg.wait(2500);
    U32 later = 0;
    emg.getTlm<U32>(DEMO_BASE + EmgDemo::CHAN_TICKS, later, __LINE__);
    emg.expectTrue(later > first, __LINE__);
}

const Svc::EmgTestCase g_tests[] = {
    {1, "DEMO-1", "SET_COUNTER sets the counter, with an event and a channel", setCounter},
    {2, "DEMO-2", "ADD_TO_COUNTER adds", addToCounter},
    {3, "DEMO-3", "an addition past the limit is refused", addPastLimitRefused},
    {4, "DEMO-4", "a failing command is seen to fail", alwaysFails},
    {5, "DEMO-5", "the signed channel follows the counter", negatedChannel},
    {6, "None", "an event nothing causes does not arrive", noSuchEvent},
    {7, "None", "a channel advances while a test waits", ticksAdvance},
};

const Svc::EmgSuiteTable g_table = {Svc::EMG_SUITE_ABI_VERSION, g_tests, 7};

}  // namespace

extern "C" const Svc::EmgSuiteTable* demoSuite_emg_register() {
    return &g_table;
}
