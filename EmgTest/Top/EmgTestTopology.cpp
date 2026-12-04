#include <EmgTest/Top/EmgTestTopologyAc.hpp>

#include <Fw/Types/MallocAllocator.hpp>
#include <Svc/Emg/EmgPosixSuiteLoader.hpp>
#include "Fw/Types/MemAllocator.hpp"

#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace EmgTest;

Fw::MallocAllocator mallocator;

namespace EmgTest {
Fw::MemAllocator& memAllocator = mallocator;
}

//! Memory that survives the process: a file mapped shared, so what EMG writes reaches the file even if the process
//! ends at once. A file that is already the right size is memory a previous run left, and so is recoverable.
class FileMappedAllocator final : public Fw::MemAllocator {
  public:
    explicit FileMappedAllocator(const char* path) : m_path(path) {}

    void* allocate(const FwEnumStoreType identifier,
                   FwSizeType& size,
                   bool& recoverable,
                   FwSizeType alignment) override {
        recoverable = false;
        const int fd = ::open(this->m_path, O_RDWR | O_CREAT, 0600);
        FW_ASSERT(fd >= 0);
        struct stat info;
        const int statStatus = ::fstat(fd, &info);
        FW_ASSERT(statStatus == 0, statStatus);
        const bool sameSize = (static_cast<FwSizeType>(info.st_size) == size);
        const int truncateStatus = ::ftruncate(fd, static_cast<off_t>(size));
        FW_ASSERT(truncateStatus == 0, truncateStatus);
        void* const memory = ::mmap(nullptr, static_cast<size_t>(size), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        FW_ASSERT(memory != MAP_FAILED);
        // The mapping stays valid after the descriptor is closed
        (void)::close(fd);
        recoverable = sameSize;
        this->m_size = static_cast<size_t>(size);
        return memory;
    }

    void deallocate(const FwEnumStoreType identifier, void* ptr) override {
        (void)::munmap(ptr, this->m_size);
    }

  private:
    const char* m_path;
    size_t m_size = 0;
};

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

    // Memory from malloc is not recoverable, so without a state file a run does not resume after a restart.
    // With a state file the memory survives a restart, as a platform's reset-proof memory would
    if (state.stateFile != nullptr) {
        static FileMappedAllocator fileAllocator(state.stateFile);
        emg.configure(0, fileAllocator);
    } else {
        emg.configure(0, mallocator);
    }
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
