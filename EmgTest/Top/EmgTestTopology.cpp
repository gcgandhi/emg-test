#include <EmgTest/Top/EmgTestTopologyAc.hpp>

#include <Fw/Types/MallocAllocator.hpp>
#include <Svc/Emg/EmgPosixSuiteLoader.hpp>
#include "Fw/Types/MemAllocator.hpp"

using namespace EmgTest;

Fw::MallocAllocator mallocator;

namespace EmgTest {
Fw::MemAllocator& memAllocator = mallocator;
}

// EMG loads suites with dlopen. A VxWorks deployment would use Svc::EmgVxWorksSuiteLoader here instead.
static Svc::EmgPosixSuiteLoader suiteLoader;

// 1 Hz from the 1 Hz timer
Svc::RateGroupDriver::DividerSet rateGroupDivisorsSet{{{1, 0}, {1, 0}}};

Svc::ActiveRateGroup::ContextArray rateGroup1Context(0);
Svc::ActiveRateGroup::ContextArray rateGroup2Context(0);

enum TopologyConstants {
    COMM_PRIORITY = 34,
};

// The demo's ids that the suites rely on must be the ones the topology gave it
static_assert(Ids::DEMO_BASE_ID == 0x10031000, "suites assume the demo component's base id");

void configureTopology(const TopologyState& state) {
    rateGroupDriverComp.configure(rateGroupDivisorsSet);
    rateGroup1Comp.configure(rateGroup1Context);
    rateGroup2Comp.configure(rateGroup2Context);

    // Memory from malloc is not recoverable, so a run does not resume after a restart here. A deployment on a
    // platform with memory that survives a reset passes an allocator for it instead.
    emg.configure(0, mallocator);
    if ((state.controlFile != nullptr) && (state.suiteDirectory != nullptr)) {
        const bool ok = emg.configureRunner(state.controlFile, state.suiteDirectory, suiteLoader);
        FW_ASSERT(ok);
    }
    // EMG looks for the demo's data products where the DataProducts subtopology writes them
    const bool dpOk = emg.configureDataProducts(DataProductsConfig::Paths::dpDir);
    FW_ASSERT(dpOk);
    if (state.logDirectory != nullptr) {
        const bool logOk = emg.configureLog(state.logDirectory);
        FW_ASSERT(logOk);
    }
}

namespace EmgTest {
void setupTopology(const TopologyState& state) {
    initComponents(state);
    setBaseIds();
    connectComponents();
    configComponents(state);
    if (state.hostname != nullptr && state.port != 0) {
        comDriver.configure(state.hostname, state.port);
    }
    configureTopology(state);
    regCommands();
    readParameters();
    loadParameters();
    startTasks(state);
    if (state.hostname != nullptr && state.port != 0) {
        Os::TaskString name("ReceiveTask");
        comDriver.start(name, COMM_PRIORITY, Default::STACK_SIZE);
    }
}

void startRateGroups(const Fw::TimeInterval& interval) {
    linuxTimer.startTimer(interval);
}

void stopRateGroups() {
    linuxTimer.quit();
}

void teardownTopology(const TopologyState& state) {
    stopTasks(state);
    freeThreads(state);
    comDriver.stop();
    (void)comDriver.join();
    emg.cleanup();
    tearDownComponents(state);
    deinitComponents(state);
}
}  // namespace EmgTest
