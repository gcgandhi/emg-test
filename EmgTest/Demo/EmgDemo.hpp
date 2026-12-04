#ifndef EMGTEST_EMGDEMO_HPP
#define EMGTEST_EMGDEMO_HPP

#include "EmgTest/Demo/EmgDemoComponentAc.hpp"

namespace EmgTest {

class EmgDemo final : public EmgDemoComponentBase {
  public:
    //! The largest counter ADD_TO_COUNTER allows
    static constexpr U32 LIMIT = 1000U;
    //! The exit status that means "restart me": what the demo exits with when EMG asks for a reset
    static constexpr int RESET_EXIT_CODE = 75;

    // The ids a test suite needs. The generated constants are protected, so they are made public here, which keeps
    // the suites tied to the model: change an id in EmgDemo.fpp and the suites follow.
    static constexpr FwOpcodeType CMD_SET_COUNTER = OPCODE_SET_COUNTER;
    static constexpr FwOpcodeType CMD_ADD_TO_COUNTER = OPCODE_ADD_TO_COUNTER;
    static constexpr FwOpcodeType CMD_ALWAYS_FAILS = OPCODE_ALWAYS_FAILS;
    static constexpr FwOpcodeType CMD_WRITE_PRODUCT = OPCODE_WRITE_PRODUCT;
    static constexpr FwEventIdType EVT_PRODUCT_WRITTEN = EVENTID_PRODUCTWRITTEN;
    //! Id of the product, the record ids, and the bytes a record id takes in the product. A product's id in its file
    //! name is the component's base id plus the container id.
    static constexpr FwDpIdType CONTAINER_ID = static_cast<FwDpIdType>(ContainerId::DemoContainer);
    static constexpr FwDpIdType RECORD_COUNTER = static_cast<FwDpIdType>(RecordId::CounterRecord);
    static constexpr FwDpIdType RECORD_TEXT = static_cast<FwDpIdType>(RecordId::TextRecord);
    static constexpr FwEventIdType EVT_COUNTER_CHANGED = EVENTID_COUNTERCHANGED;
    static constexpr FwEventIdType EVT_ADD_REFUSED = EVENTID_ADDREFUSED;
    static constexpr FwChanIdType CHAN_COUNTER = CHANNELID_COUNTER;
    static constexpr FwChanIdType CHAN_TICKS = CHANNELID_TICKS;
    static constexpr FwChanIdType CHAN_NEGATED = CHANNELID_NEGATED;

    explicit EmgDemo(const char* const compName);
    ~EmgDemo() = default;

  private:
    // EMG test suites are built separately, loaded at run time, and need to read this component's private state.
    // A suite defines EmgTest::EmgDemoSuiteAccess itself; it need not be defined anywhere else, so naming it here costs
    // nothing in a build that has no suite. It must be in namespace EmgTest, or the suite's class is a different one.
    friend class EmgDemoSuiteAccess;

    void resetIn_handler(FwIndexType portNum) override;
    void schedIn_handler(FwIndexType portNum, U32 context) override;
    void SET_COUNTER_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value) override;
    void ADD_TO_COUNTER_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 amount) override;
    void ALWAYS_FAILS_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) override;
    void WRITE_PRODUCT_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value, const Fw::CmdStringArg& label) override;

    //! Store a new counter value and report it
    void setCounter(U32 value);

    U32 m_counter;
    U32 m_ticks;
};

}  // namespace EmgTest

#endif
