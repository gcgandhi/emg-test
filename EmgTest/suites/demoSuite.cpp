// ======================================================================
// \title  demoSuite.cpp
// \brief  An EMG test suite for EmgTest::EmgDemo, built as a shared object and loaded by EMG at run time
//
// It checks all three ways a test sees a component: send a command, watch the event it causes, read the channel it
// updates. The ids come from the component's own generated header, so a change to the model is followed here.
// ======================================================================

#include <EmgTest/Demo/EmgDemo.hpp>
#include <Fw/Cmd/CmdString.hpp>
#include <Svc/Emg/Emg.hpp>
#include <Svc/Emg/EmgSuite.hpp>

// The running demo component, defined by the deployment. Declared here by hand so the suite does not need the whole
// topology header.
namespace EmgTest {
extern EmgDemo demo;

//! Reads the demo's private state. EmgDemo names this class as a friend, so it can, and the compiler checks that
//! it may: if the friend line is removed from EmgDemo.hpp this file stops compiling. Defined here and nowhere else.
class EmgDemoSuiteAccess {
  public:
    static U32 counter(const EmgDemo& component) { return component.m_counter; }
    static U32 ticks(const EmgDemo& component) { return component.m_ticks; }
    //! Set the counter directly, as a test sets up a state a command could not reach
    static void forceCounter(EmgDemo& component, U32 value) { component.m_counter = value; }
};
}  // namespace EmgTest

namespace {

using EmgTest::EmgDemo;
using EmgTest::EmgDemoSuiteAccess;

// The demo's id base, from the deployment's instances.fpp
constexpr FwOpcodeType DEMO_BASE = 0x10031000;
constexpr U32 WAIT_MS = 5000;

//! 1: SET_COUNTER is accepted, reported as an event with its value, and shown on the channel
void setCounter(Svc::Emg& emg) {
    const U32 value = 42;
    EMG_SEND_CMD(emg, DEMO_BASE + EmgDemo::CMD_SET_COUNTER, Fw::CmdResponse::OK, WAIT_MS, value);
    // The event's argument is the new value, and verifyEventArgs serializes it the way the event does
    EMG_VERIFY_EVENT_ARGS(emg, DEMO_BASE + EmgDemo::EVT_COUNTER_CHANGED, WAIT_MS, value);
    EMG_VERIFY_TLM(emg, U32, DEMO_BASE + EmgDemo::CHAN_COUNTER, value, WAIT_MS);
}

//! 2: ADD_TO_COUNTER adds to what is there
void addToCounter(Svc::Emg& emg) {
    EMG_SEND_CMD(emg, DEMO_BASE + EmgDemo::CMD_SET_COUNTER, Fw::CmdResponse::OK, WAIT_MS, static_cast<U32>(10));
    EMG_SEND_CMD(emg, DEMO_BASE + EmgDemo::CMD_ADD_TO_COUNTER, Fw::CmdResponse::OK, WAIT_MS, static_cast<U32>(5));
    EMG_VERIFY_TLM(emg, U32, DEMO_BASE + EmgDemo::CHAN_COUNTER, 15U, WAIT_MS);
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
}

//! 6: an event that nothing causes does not arrive
void noSuchEvent(Svc::Emg& emg) {
    EMG_VERIFY_EVENT_ABSENT(emg, DEMO_BASE + EmgDemo::EVT_ADD_REFUSED, 500);
}

//! 7: the tick channel counts up while a test waits
void ticksAdvance(Svc::Emg& emg) {
    U32 first = 0;
    const bool read = emg.getTlm<U32>(DEMO_BASE + EmgDemo::CHAN_TICKS, first, __LINE__);
    // Ticks arrive once a second, so after two and a half seconds the channel has moved on
    emg.wait(2500);
    U32 later = 0;
    emg.getTlm<U32>(DEMO_BASE + EmgDemo::CHAN_TICKS, later, __LINE__);
    EMG_EXPECT_TRUE(emg, read && (later > first));
}

//! 8: the private counter agrees with what the component reports, and a state a command cannot reach can be set up
void privateState(Svc::Emg& emg) {
    EMG_SEND_CMD(emg, DEMO_BASE + EmgDemo::CMD_SET_COUNTER, Fw::CmdResponse::OK, WAIT_MS, static_cast<U32>(123));
    // The private member holds what the command set, whatever the channel says
    EMG_EXPECT_TRUE(emg, EmgDemoSuiteAccess::counter(EmgTest::demo) == 123U);
    // The component has run its tick handler, so its private tick count is above zero
    EMG_EXPECT_TRUE(emg, EmgDemoSuiteAccess::ticks(EmgTest::demo) > 0U);
    // No command sets the counter above LIMIT, but ADD_TO_COUNTER must still refuse to go further from there. Setting
    // the private member reaches the state directly.
    EmgDemoSuiteAccess::forceCounter(EmgTest::demo, EmgDemo::LIMIT + 500U);
    EMG_SEND_CMD(emg, DEMO_BASE + EmgDemo::CMD_ADD_TO_COUNTER, Fw::CmdResponse::VALIDATION_ERROR, WAIT_MS,
                 static_cast<U32>(1));
    // The refused command left the private counter alone
    EMG_EXPECT_TRUE(emg, EmgDemoSuiteAccess::counter(EmgTest::demo) == EmgDemo::LIMIT + 500U);
}

//! The id a product has in its file name: the component's base id plus the container id
constexpr FwDpIdType PRODUCT_ID = static_cast<FwDpIdType>(DEMO_BASE) + EmgDemo::CONTAINER_ID;
//! The id a record has inside the product: the component's base id plus the record id, as the generated code writes it
constexpr FwDpIdType COUNTER_RECORD_ID = static_cast<FwDpIdType>(DEMO_BASE) + EmgDemo::RECORD_COUNTER;
constexpr FwDpIdType TEXT_RECORD_ID = static_cast<FwDpIdType>(DEMO_BASE) + EmgDemo::RECORD_TEXT;
//! The priority the demo's container is declared with in EmgDemo.fpp
constexpr U32 PRODUCT_PRIORITY = 10;

//! Send WRITE_PRODUCT, which makes the demo hand a product to the DataProducts subtopology
void writeProduct(Svc::Emg& emg, U32 value, const char* label) {
    Fw::CmdStringArg text(label);
    emg.sendCmd(DEMO_BASE + EmgDemo::CMD_WRITE_PRODUCT, Fw::CmdResponse::OK, WAIT_MS, __LINE__, value, text);
}

//! 9: a data product the demo writes is found on disk, with the header and the records it was given, in order
void productWritten(Svc::Emg& emg) {
    const Fw::Time start = emg.dpNow();
    writeProduct(emg, 77, "hello product");
    // The product reaches the disk after the DataProducts components have run, so the check waits for it
    EMG_VERIFY_DP_EXISTS(emg, PRODUCT_ID, start, WAIT_MS);
    emg.dpExpectPriority(PRODUCT_PRIORITY, __LINE__);
    EMG_DP_EXPECT(emg, FwDpIdType, COUNTER_RECORD_ID);
    EMG_DP_EXPECT(emg, U32, 77U);
    EMG_DP_EXPECT(emg, FwDpIdType, TEXT_RECORD_ID);
    emg.dpExpectString("hello product", __LINE__);
    // Every byte is accounted for, and the hash of the data is good
    EMG_DP_END(emg);
}

//! 10: no product exists for an id the demo never writes
void productAbsent(Svc::Emg& emg) {
    EMG_VERIFY_DP_ABSENT(emg, PRODUCT_ID + 1, Fw::Time(), 1500);
}

//! 11: of two products, the one at or after the given time is found, not the older one
void productNewest(Svc::Emg& emg) {
    writeProduct(emg, 1, "older");
    emg.wait(50);
    const Fw::Time between = emg.dpNow();
    emg.wait(50);
    writeProduct(emg, 2, "newer");
    EMG_VERIFY_DP_EXISTS(emg, PRODUCT_ID, between, WAIT_MS);
    EMG_DP_EXPECT(emg, FwDpIdType, COUNTER_RECORD_ID);
    EMG_DP_EXPECT(emg, U32, 2U);
    EMG_DP_EXPECT(emg, FwDpIdType, TEXT_RECORD_ID);
    emg.dpExpectString("newer", __LINE__);
    EMG_DP_END(emg);
}

const Svc::EmgTestCase g_tests[] = {
    {1, "DEMO-1", "SET_COUNTER sets the counter, with an event and a channel", setCounter},
    {2, "DEMO-2", "ADD_TO_COUNTER adds", addToCounter},
    {3, "DEMO-3", "an addition past the limit is refused", addPastLimitRefused},
    {4, "DEMO-4", "a failing command is seen to fail", alwaysFails},
    {5, "DEMO-5", "the signed channel follows the counter", negatedChannel},
    {6, "None", "an event nothing causes does not arrive", noSuchEvent},
    {7, "None", "a channel advances while a test waits", ticksAdvance},
    {8, "None", "a suite reads and sets the demo's private state", privateState},
    {9, "None", "a data product is found, and its header and records match", productWritten},
    {10, "None", "no product exists for an id never written", productAbsent},
    {11, "None", "the product at or after a time is found, not an older one", productNewest},
};

const Svc::EmgSuiteTable g_table = {Svc::EMG_SUITE_ABI_VERSION, g_tests, 11};

}  // namespace

extern "C" const Svc::EmgSuiteTable* demoSuite_emg_register() {
    return &g_table;
}
