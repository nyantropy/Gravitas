#include "ISceneFrameStats.h"
ISceneFrameStats::~ISceneFrameStats() = default;
void ISceneFrameStats::populateFrameStats(GtsFrameStats& /*stats*/) const {}
void ISceneFrameStats::onFrameStats(const GtsFrameStats& /*stats*/) {}
