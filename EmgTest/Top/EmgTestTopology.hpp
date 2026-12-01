#ifndef EMGTEST_EMGTESTTOPOLOGY_HPP
#define EMGTEST_EMGTESTTOPOLOGY_HPP

#include <EmgTest/Top/EmgTestTopologyDefs.hpp>

namespace EmgTest {
void setupTopology(const TopologyState& state);
void teardownTopology(const TopologyState& state);
void startRateGroups(const Fw::TimeInterval& interval);
void stopRateGroups();
}  // namespace EmgTest

#endif
