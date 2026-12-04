// -*- C++ -*-
//
// Package:    CondTools/SiPhase2BadStripsByHandBuilder
// Class:      SiPhase2BadStripsByHandBuilder
//
/**\class SiPhase2BadStripsByHandBuilder SiPhase2BadStripsByHandBuilder.cc CondTools/SiPhase2Tracker/plugins/SiPhase2BadStripsByHandBuilder.cc

 Description: Translates a hand-specified text list of Phase-2 Outer Tracker strip-type sensor DetIds (SS, PS-s)
 into a SiStripBadStrip payload, marking each listed sensor's entire channel range as bad, and writes it to
 sqlite. Meant to be deployed under a dedicated label on SiPhase2OuterTrackerBadStripRcd, distinct from the
 existing random-fraction channel-level label. Pixel-type sensors (IT, and OT's PS-p) are handled by a separate
 builder (SiPhase2BadPixelsByHandBuilder) writing SiPixelQuality.

 Implementation: Each listed DetId must exist in the geometry and be a strip-type Outer Tracker sensor (Ph2SS or
 Ph2PSS). The whole sensor is marked bad by encoding a single bad-channel range covering every channel
 Phase2TrackerDigi::pixelToChannel() can produce for that sensor's (nrows, ncolumns) - not simply
 nrows*ncolumns, since column is packed at a fixed bit-10 stride and leaves gaps for sensors with
 ncolumns > 1.
*/
//
// Original Author:  Stef Duponcheel
//         Created:  Tue, 01 Dec 2026 14:00:00 GMT
//

// system include files
#include <vector>
#include <memory>
#include <set>
#include <fstream>

// user include files
#include "CommonTools/ConditionDBWriter/interface/ConditionDBWriter.h"
#include "CondFormats/SiStripObjects/interface/SiStripBadStrip.h"

#include "DataFormats/DetId/interface/DetId.h"
#include "DataFormats/Phase2TrackerDigi/interface/Phase2TrackerDigi.h"

#include "FWCore/MessageLogger/interface/MessageLogger.h"
#include "FWCore/ParameterSet/interface/ConfigurationDescriptions.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/ParameterSet/interface/ParameterSetDescription.h"
#include "FWCore/ServiceRegistry/interface/Service.h"
#include "FWCore/Utilities/interface/Exception.h"

#include "Geometry/CommonTopologies/interface/PixelGeomDetUnit.h"
#include "Geometry/CommonTopologies/interface/PixelTopology.h"
#include "Geometry/CommonTopologies/interface/StackGeomDet.h"
#include "Geometry/Records/interface/TrackerDigiGeometryRecord.h"
#include "Geometry/TrackerGeometryBuilder/interface/TrackerGeometry.h"

namespace {
  using Phase2TrackerGeomDetUnit = PixelGeomDetUnit;
  const std::string kBadStripByHandRecord = "SiPhase2OuterTrackerBadStripRcd";
}  // namespace

//
// class declaration
//

class SiPhase2BadStripsByHandBuilder : public ConditionDBWriter<SiStripBadStrip> {
public:
  explicit SiPhase2BadStripsByHandBuilder(const edm::ParameterSet&);
  ~SiPhase2BadStripsByHandBuilder() override = default;

  static void fillDescriptions(edm::ConfigurationDescriptions& descriptions);

private:
  void algoBeginRun(const edm::Run& run, const edm::EventSetup& es) override;
  uint32_t validateDetId(uint32_t id) const;
  std::unique_ptr<SiStripBadStrip> getNewObject() override;

  const bool printdebug_;
  const TrackerGeometry* tkGeom_;
  edm::ESGetToken<TrackerGeometry, TrackerDigiGeometryRecord> geomToken_;
  const std::string badStripListFile_;
};
//
// constructor
//
SiPhase2BadStripsByHandBuilder::SiPhase2BadStripsByHandBuilder(const edm::ParameterSet& iConfig)
    : ConditionDBWriter<SiStripBadStrip>(iConfig),
      printdebug_(iConfig.getUntrackedParameter<bool>("printDebug")),
      tkGeom_(nullptr),
      geomToken_(esConsumes<edm::Transition::BeginRun>()),
      badStripListFile_(iConfig.getParameter<std::string>("badStripListFile")) {
  if (badStripListFile_.empty()) {
    throw cms::Exception("SiPhase2BadStripsByHandBuilder") << "badStripListFile must be set.";
  }
}
//
// member functions
//
void SiPhase2BadStripsByHandBuilder::algoBeginRun(const edm::Run& run, const edm::EventSetup& es) {
  if (!tkGeom_) {
    tkGeom_ = &es.getData(geomToken_);
  }
}

uint32_t SiPhase2BadStripsByHandBuilder::validateDetId(uint32_t id) const {
  const GeomDet* det = tkGeom_->idToDet(DetId(id));  // throws if id doesn't exist in the geometry

  if (dynamic_cast<const StackGeomDet*>(det)) {
    throw cms::Exception("SiPhase2BadStripsByHandBuilder")
        << "DetId " << id << " is an OT stack, not a sensor. List both of its sensor DetIds instead.";
  }

  TrackerGeometry::ModuleType type = tkGeom_->getDetectorType(DetId(id));
  bool isOTStrip = (type == TrackerGeometry::ModuleType::Ph2SS || type == TrackerGeometry::ModuleType::Ph2PSS);
  if (!isOTStrip) {
    throw cms::Exception("SiPhase2BadStripsByHandBuilder")
        << "DetId " << id << " is not an Outer Tracker strip-type (SS or PS-s) sensor";
  }

  return id;
}

std::unique_ptr<SiStripBadStrip> SiPhase2BadStripsByHandBuilder::getNewObject() {
  auto obj = std::make_unique<SiStripBadStrip>();
  std::set<uint32_t> badDetIds;
  uint32_t id;

  edm::FileInPath stripListPath(badStripListFile_);
  std::ifstream stripListFile;
  stripListFile.open(stripListPath.fullPath().c_str());
  if (!stripListFile.is_open()) {
    throw cms::Exception("SiPhase2BadStripsByHandBuilder") << "Could not open badStripListFile: " << badStripListFile_;
  }
  while (stripListFile >> id) {
    badDetIds.insert(validateDetId(id));
  }

  edm::LogInfo("SiPhase2BadStripsByHandBuilder")
      << "Writing " << badDetIds.size() << " disabled sensors to " << kBadStripByHandRecord;

  for (uint32_t detId : badDetIds) {
    const GeomDet* det = tkGeom_->idToDet(DetId(detId));
    const auto* ph2det = dynamic_cast<const Phase2TrackerGeomDetUnit*>(det);
    const PixelTopology& topol = ph2det->specificTopology();
    const int nrows = topol.nrows();
    const int ncols = topol.ncolumns();

    // Phase2TrackerDigi::pixelToChannel() packs column into bits starting at bit 10 (i.e. a fixed
    // stride of 1024), not at nrows. So for any sensor with ncolumns > 1, nrows*ncolumns
    // undercounts the real channel span - there's an unused gap between each column's rows and
    // the next column's base. Use the real encoding to find the true top channel instead.
    const unsigned int totalChannels = io_v1::Phase2TrackerDigi::pixelToChannel(nrows - 1, ncols - 1) + 1;
    unsigned int wholeSensorBad = obj->encodePhase2(0, totalChannels);
    std::vector<unsigned int> range{wholeSensorBad};
    if (!obj->put(detId, SiStripBadStrip::Range(range.begin(), range.end()))) {
      edm::LogError("SiPhase2BadStripsByHandBuilder") << "DetId " << detId << " already exists";
    }
    if (printdebug_) {
      edm::LogInfo("SiPhase2BadStripsByHandBuilder")
          << "Added disabled DetId " << detId << " (" << totalChannels << " channels)";
    }
  }

  edm::Service<cond::service::PoolDBOutputService> mydbservice;
  if (mydbservice.isAvailable()) {
    if (mydbservice->isNewTagRequest(kBadStripByHandRecord)) {
      mydbservice->createOneIOV<SiStripBadStrip>(*obj, mydbservice->beginOfTime(), kBadStripByHandRecord);
    } else {
      mydbservice->appendOneIOV<SiStripBadStrip>(*obj, mydbservice->currentTime(), kBadStripByHandRecord);
    }
  } else {
    edm::LogError("SiPhase2BadStripsByHandBuilder") << "PoolDBOutputService not available";
  }

  return obj;
}

void SiPhase2BadStripsByHandBuilder::fillDescriptions(edm::ConfigurationDescriptions& descriptions) {
  edm::ParameterSetDescription desc;
  desc.setComment(
      "Builds a SiStripBadStrip payload, marking whole sensors bad, from a hand-specified list of Phase-2 Outer "
      "Tracker strip-type DetIds.");
  ConditionDBWriter::fillPSetDescription(desc);
  desc.addUntracked<bool>("printDebug", false);
  desc.add<std::string>("badStripListFile")
      ->setComment("Path to a plain text file, one Outer Tracker strip-type (SS or PS-s) sensor DetId per line");
  descriptions.addWithDefaultLabel(desc);
}

//define this as a plug-in
#include "FWCore/PluginManager/interface/ModuleDef.h"
#include "FWCore/Framework/interface/MakerMacros.h"
DEFINE_FWK_MODULE(SiPhase2BadStripsByHandBuilder);
