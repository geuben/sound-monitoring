#include "NodeConfig.h"

namespace {
template <typename T>
bool inRange(T v, T lo, T hi) {
    return v >= lo && v <= hi;
}
template <typename T>
void pull(T& v, T lo, T hi) {
    if (v < lo) v = lo;
    else if (v > hi) v = hi;
}
}  // namespace

bool validateConfig(const NodeConfig& c) {
    using namespace nodecfg;
    return inRange(c.calOffsetDb, kCalOffsetMin, kCalOffsetMax) &&
           inRange(c.adcFullscaleV, kAdcFullscaleMin, kAdcFullscaleMax) &&
           inRange(c.emaAlpha, kEmaAlphaMin, kEmaAlphaMax) &&
           inRange(c.reportMs, kReportMsMin, kReportMsMax) &&
           inRange(c.spikeRelDb, kSpikeRelMin, kSpikeRelMax) &&
           inRange(c.spikeFloorDb, kSpikeFloorMin, kSpikeFloorMax) &&
           inRange(c.spikeHystDb, kSpikeHystMin, kSpikeHystMax) &&
           inRange(c.spikeMinMs, kSpikeMinMsMin, kSpikeMinMsMax) &&
           inRange(c.spikeArmingMs, kSpikeArmingMsMin, kSpikeArmingMsMax) &&
           inRange(c.spikeLingerMs, kSpikeLingerMsMin, kSpikeLingerMsMax);
}

void clampConfig(NodeConfig& c) {
    using namespace nodecfg;
    pull(c.calOffsetDb, kCalOffsetMin, kCalOffsetMax);
    pull(c.adcFullscaleV, kAdcFullscaleMin, kAdcFullscaleMax);
    pull(c.emaAlpha, kEmaAlphaMin, kEmaAlphaMax);
    pull(c.reportMs, kReportMsMin, kReportMsMax);
    pull(c.spikeRelDb, kSpikeRelMin, kSpikeRelMax);
    pull(c.spikeFloorDb, kSpikeFloorMin, kSpikeFloorMax);
    pull(c.spikeHystDb, kSpikeHystMin, kSpikeHystMax);
    pull(c.spikeMinMs, kSpikeMinMsMin, kSpikeMinMsMax);
    pull(c.spikeArmingMs, kSpikeArmingMsMin, kSpikeArmingMsMax);
    pull(c.spikeLingerMs, kSpikeLingerMsMin, kSpikeLingerMsMax);
}
