// -*- C++ -*-
//
// Package:    CondTools/SiPhase2BadStripsByHandReader
// Class:      SiPhase2BadStripsByHandReader
//
/**\class SiPhase2BadStripsByHandReader SiPhase2BadStripsByHandReader.cc CondTools/SiPhase2Tracker/plugins/SiPhase2BadStripsByHandReader.cc

 Description: Reads back a SiStripBadStrip payload from the EventSetup, via a configurable label on
 SiPhase2OuterTrackerBadStripRcd, and reports for each DetId whether it is fully disabled (every channel bad,
 as written by SiPhase2BadStripsByHandBuilder) or only partially bad.

 Implementation: Verification tool for the builder output. Compares the number of bad channels decoded from
 the payload against the sensor's total channel count (nrows*ncolumns) from its topology.
*/
//
// Original Author:  Stef Duponcheel
//         Created:  Tue, 01 Dec 2026 14:00:00 GMT
//

#include <string>
#include <vector>

#include "CondFormats/DataRecord/interface/SiPhase2OuterTrackerCondDataRecords.h"
#include "CondFormats/SiStripObjects/interface/SiStripBadStrip.h"

#include "DataFormats/DetId/interface/DetId.h"

#include "FWCore/Framework/interface/Event.h"
#include "FWCore/Framework/interface/EventSetup.h"
#include "FWCore/Framework/interface/Frameworkfwd.h"
#include "FWCore/Framework/interface/global/EDAnalyzer.h"
#include "FWCore/MessageLogger/interface/MessageLogger.h"
#include "FWCore/ParameterSet/interface/ConfigurationDescriptions.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/ParameterSet/interface/ParameterSetDescription.h"

#include "Geometry/CommonTopologies/interface/PixelGeomDetUnit.h"
#include "Geometry/CommonTopologies/interface/PixelTopology.h"
#include "Geometry/Records/interface/TrackerDigiGeometryRecord.h"
#include "Geometry/TrackerGeometryBuilder/interface/TrackerGeometry.h"

namespace {
  using Phase2TrackerGeomDetUnit = PixelGeomDetUnit;
}  // namespace

//
// class declaration
//
class SiPhase2BadStripsByHandReader : public edm::global::EDAnalyzer<> {
public:
  explicit SiPhase2BadStripsByHandReader(const edm::ParameterSet& iConfig)
      : printdebug_(iConfig.getUntrackedParameter<bool>("printDebug")),
        geomToken_(esConsumes()),
        badStripToken_(esConsumes(edm::ESInputTag{"", iConfig.getParameter<std::string>("label")})) {}

  ~SiPhase2BadStripsByHandReader() override = default;
  void analyze(edm::StreamID, edm::Event const&, edm::EventSetup const&) const override;
  static void fillDescriptions(edm::ConfigurationDescriptions& descriptions);

private:
  const bool printdebug_;
  const edm::ESGetToken<TrackerGeometry, TrackerDigiGeometryRecord> geomToken_;
  const edm::ESGetToken<SiStripBadStrip, SiPhase2OuterTrackerBadStripRcd> badStripToken_;
};

void SiPhase2BadStripsByHandReader::analyze(edm::StreamID, edm::Event const&, edm::EventSetup const& iSetup) const {
  const auto& tkGeom = iSetup.getData(geomToken_);
  const auto& payload = iSetup.getData(badStripToken_);

  std::vector<uint32_t> detIds;
  payload.getDetIds(detIds);

  edm::LogInfo("SiPhase2BadStripsByHandReader") << "Read " << detIds.size() << " disabled components.";

  if (printdebug_) {
    for (uint32_t id : detIds) {
      SiStripBadStrip::Range range = payload.getRange(id);
      int nBadChannels = 0;
      for (auto it = range.first; it != range.second; ++it) {
        nBadChannels += payload.decodePhase2(*it).range;
      }

      const GeomDet* det = tkGeom.idToDet(DetId(id));
      const auto* ph2det = dynamic_cast<const Phase2TrackerGeomDetUnit*>(det);
      const PixelTopology& topol = ph2det->specificTopology();
      int totalChannels = topol.nrows() * topol.ncolumns();

      if (nBadChannels >= totalChannels) {
        edm::LogInfo("SiPhase2BadStripsByHandReader") << "Disabled sensor " << id << " (all " << totalChannels
                                                       << " channels bad)";
      } else {
        edm::LogInfo("SiPhase2BadStripsByHandReader")
            << "Partially disabled sensor " << id << " (" << nBadChannels << "/" << totalChannels
            << " channels bad)";
      }
    }
  }
}

void SiPhase2BadStripsByHandReader::fillDescriptions(edm::ConfigurationDescriptions& descriptions) {
  edm::ParameterSetDescription desc;
  desc.addUntracked<bool>("printDebug", false);
  desc.add<std::string>("label", "");
  descriptions.addWithDefaultLabel(desc);
}

#include "FWCore/PluginManager/interface/ModuleDef.h"
#include "FWCore/Framework/interface/MakerMacros.h"
DEFINE_FWK_MODULE(SiPhase2BadStripsByHandReader);
