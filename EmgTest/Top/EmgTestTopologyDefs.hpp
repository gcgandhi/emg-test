#ifndef EMGTEST_EMGTESTTOPOLOGYDEFS_HPP
#define EMGTEST_EMGTESTTOPOLOGYDEFS_HPP

// The generated ComCcsds setup calls memset without including it
#include <cstring>

#include "EmgTest/Demo/EmgDemo.hpp"
#include "EmgTest/Top/FppConstantsAc.hpp"
#include "Svc/Emg/Emg.hpp"

#include "Svc/Subtopologies/CdhCore/PingEntries.hpp"
#include "Svc/Subtopologies/ComCcsds/PingEntries.hpp"
#include "Svc/Subtopologies/DataProducts/PingEntries.hpp"

#include "Svc/Subtopologies/CdhCore/SubtopologyTopologyDefs.hpp"
#include "Svc/Subtopologies/ComCcsds/SubtopologyTopologyDefs.hpp"
#include "Svc/Subtopologies/DataProducts/SubtopologyTopologyDefs.hpp"

namespace PingEntries {
namespace EmgTest_rateGroup1Comp {
enum { WARN = 3, FATAL = 5 };
}
namespace EmgTest_rateGroup2Comp {
enum { WARN = 3, FATAL = 5 };
}
// EMG runs a test inside its tick handler, and a test may wait many seconds for an event or a response. While it
// does, EMG cannot answer a health ping, so a tight limit would report a healthy EMG as hung. These allow a test to
// wait about a minute.
namespace EmgTest_emg {
enum { WARN = 30, FATAL = 60 };
}
}  // namespace PingEntries

namespace EmgTest {

extern Fw::MemAllocator& memAllocator;

struct TopologyState {
    const char* hostname;                 //!< Hostname for TCP communication
    U16 port;                             //!< Port for TCP communication
    const char* controlFile;              //!< Path of the EMG test control file
    const char* suiteDirectory;           //!< Directory EMG loads test suites from
    const char* logDirectory;             //!< Directory EMG writes run logs to; null for none
    const char* stateFile;                //!< File that holds EMG's state across a restart; null for memory that does not survive
    CdhCore::SubtopologyState cdhCore;    //!< Subtopology state for CdhCore
    ComCcsds::SubtopologyState comCcsds;  //!< Subtopology state for ComCcsds
    DataProducts::SubtopologyState dataProducts;  //!< Subtopology state for DataProducts
};

namespace PingEntries = ::PingEntries;
}  // namespace EmgTest
#endif
