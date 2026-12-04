#include "EmgTest/Demo/EmgDemo.hpp"

#include <unistd.h>

namespace EmgTest {

EmgDemo::EmgDemo(const char* const compName) : EmgDemoComponentBase(compName), m_counter(0), m_ticks(0) {}

void EmgDemo::setCounter(U32 value) {
    this->m_counter = value;
    this->log_ACTIVITY_HI_CounterChanged(value);
    this->tlmWrite_Counter(value);
    // The negated value is signed, so a value past the largest I32 is clamped rather than wrapped
    const U32 largest = 0x7FFFFFFFU;
    const I32 negated = (value > largest) ? -static_cast<I32>(largest) : -static_cast<I32>(value);
    this->tlmWrite_Negated(negated);
}

void EmgDemo::resetIn_handler(FwIndexType portNum) {
    // _exit and not exit: a reset runs no destructors and flushes nothing, and EMG's state is in a shared mapping the
    // kernel keeps
    ::_exit(RESET_EXIT_CODE);
}

void EmgDemo::schedIn_handler(FwIndexType portNum, U32 context) {
    this->m_ticks++;
    this->tlmWrite_Ticks(this->m_ticks);
}

void EmgDemo::SET_COUNTER_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value) {
    this->setCounter(value);
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

void EmgDemo::ADD_TO_COUNTER_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 amount) {
    // Written so the sum cannot wrap: the limit is checked against what room is left
    if (amount > (LIMIT - ((this->m_counter < LIMIT) ? this->m_counter : LIMIT))) {
        this->log_WARNING_LO_AddRefused(amount, LIMIT);
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
        return;
    }
    this->setCounter(this->m_counter + amount);
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

void EmgDemo::ALWAYS_FAILS_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) {
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
}

void EmgDemo::WRITE_PRODUCT_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 value, const Fw::CmdStringArg& label) {
    const FwSizeType size = SIZE_OF_CounterRecord_RECORD + SIZE_OF_TextRecord_RECORD;
    DpContainer container;
    if (this->dpGet_DemoContainer(size, container) != Fw::Success::SUCCESS) {
        this->log_WARNING_LO_ProductMemoryFailed();
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
        return;
    }
    container.serializeRecord_CounterRecord(value);
    container.serializeRecord_TextRecord(label);
    this->dpSend(container);
    this->log_ACTIVITY_LO_ProductWritten(value);
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

}  // namespace EmgTest
