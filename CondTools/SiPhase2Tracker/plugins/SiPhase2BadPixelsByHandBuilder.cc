// -*- C++ -*-
//
// Package:    CondTools/SiPhase2BadPixelsByHandBuilder
// Class:      SiPhase2BadPixelsByHandBuilder
//
/**\class SiPhase2BadPixelsByHandBuilder SiPhase2BadPixelsByHandBuilder.cc CondTools/SiPhase2Tracker/plugins/SiPhase2BadPixelsByHandBuilder.cc

 Description: Translates a hand-specified text list of Phase-2 pixel-type sensor DetIds into a SiPixelQuality
 payload and writes it to sqlite. Covers Inner Tracker sensors (Record SiPhase2InnerTrackerBadPixelRcd) and the
 Outer Tracker's macro-pixel (PS-p) sensors (Record SiPhase2OuterTrackerBadPixelRcd); strip-type OT sensors
 (SS, PS-s) are handled by a separate builder writing SiStripBadStrip.

 Implementation: Each listed DetId must exist in the geometry, must be a sensor (not a bare OT stack DetId), and
 must be a pixel-type sensor matching the Record (Inner Tracker pixel, or Outer Tracker PS-p).
*/
//
// Original Author:  Stef Duponcheel
//         Created:  Tue, 01 Dec 2026 14:00:00 GMT
//
//

// system include files
#include <vector>
#include <memory>
#include <map>
#include <set>
#include <fstream>

// user include files
#include "CommonTools/ConditionDBWriter/interface/ConditionDBWriter.h"
#include "CondFormats/SiPixelObjects/interface/SiPixelQuality.h"

#include "DataFormats/DetId/interface/DetId.h"

#include "FWCore/MessageLogger/interface/MessageLogger.h"
#include "FWCore/ParameterSet/interface/ConfigurationDescriptions.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/ParameterSet/interface/ParameterSetDescription.h"
#include "FWCore/ServiceRegistry/interface/Service.h"
#include "FWCore/Utilities/interface/Exception.h"

#include "Geometry/Records/interface/TrackerDigiGeometryRecord.h"
#include "Geometry/TrackerGeometryBuilder/interface/TrackerGeometry.h"
#include "Geometry/CommonTopologies/interface/StackGeomDet.h"

//
// class declaration
//

class SiPhase2BadPixelsByHandBuilder : public ConditionDBWriter<SiPixelQuality> {
public:
  explicit SiPhase2BadPixelsByHandBuilder(const edm::ParameterSet&);
  ~SiPhase2BadPixelsByHandBuilder() override;

  static void fillDescriptions(edm::ConfigurationDescriptions& descriptions);

private:
  void algoBeginRun(const edm::Run& run, const edm::EventSetup& es) override;
  uint32_t validateDetId(uint32_t id) const;
  std::unique_ptr<SiPixelQuality> getNewObject() override;

  const bool printdebug_;
  const TrackerGeometry* tkGeom_;
  edm::ESGetToken<TrackerGeometry, TrackerDigiGeometryRecord> geomToken_;
  const std::string badPixelListFile_;
  const std::string targetRecord_;
};
//
// constructor
//
SiPhase2BadPixelsByHandBuilder::SiPhase2BadPixelsByHandBuilder(const edm::ParameterSet& iConfig)
    : ConditionDBWriter<SiPixelQuality>(iConfig),
      printdebug_(iConfig.getUntrackedParameter<bool>("printDebug")),
      tkGeom_(nullptr),
      geomToken_(esConsumes<edm::Transition::BeginRun>()),
      badPixelListFile_(iConfig.getParameter<std::string>("badPixelListFile")),
      targetRecord_(iConfig.getParameter<std::string>("Record")) {
  if (targetRecord_ != "SiPhase2OuterTrackerBadPixelRcd" && targetRecord_ != "SiPhase2InnerTrackerBadPixelRcd") {
    throw cms::Exception("SiPhase2BadPixelsByHandBuilder")
        << "Record must be SiPhase2OuterTrackerBadPixelRcd or SiPhase2InnerTrackerBadPixelRcd, got '" << targetRecord_
        << "'";
  }
  if (badPixelListFile_.empty()) {
    throw cms::Exception("SiPhase2BadPixelsByHandBuilder") << "badPixelListFile must be set.";
  }
}
//
// member functions
//
SiPhase2BadPixelsByHandBuilder::~SiPhase2BadPixelsByHandBuilder() = default;

void SiPhase2BadPixelsByHandBuilder::algoBeginRun(const edm::Run& run, const edm::EventSetup& es) {
  if (!tkGeom_) {
    tkGeom_ = &es.getData(geomToken_);
  }
}

uint32_t SiPhase2BadPixelsByHandBuilder::validateDetId(uint32_t id) const {
  const GeomDet* det = tkGeom_->idToDet(DetId(id));  // throws if id doesn't exist in the geometry

  if (dynamic_cast<const StackGeomDet*>(det)) {
    throw cms::Exception("SiPhase2BadPixelsByHandBuilder")
        << "DetId " << id << " is an OT stack, not a sensor. List both of its sensor DetIds instead.";
  }

  TrackerGeometry::ModuleType type = tkGeom_->getDetectorType(DetId(id));
  bool isITPixel = (type == TrackerGeometry::ModuleType::Ph2PXB || type == TrackerGeometry::ModuleType::Ph2PXF ||
                    type == TrackerGeometry::ModuleType::Ph2PXB3D);
  bool isOTMacroPixel = (type == TrackerGeometry::ModuleType::Ph2PSP);

  if (targetRecord_ == "SiPhase2InnerTrackerBadPixelRcd" && !isITPixel) {
    throw cms::Exception("SiPhase2BadPixelsByHandBuilder") << "DetId " << id << " is not an Inner Tracker pixel sensor";
  }
  if (targetRecord_ == "SiPhase2OuterTrackerBadPixelRcd" && !isOTMacroPixel) {
    throw cms::Exception("SiPhase2BadPixelsByHandBuilder")
        << "DetId " << id << " is not an Outer Tracker macro-pixel (PS-p) sensor";
  }

  return id;
}

std::unique_ptr<SiPixelQuality> SiPhase2BadPixelsByHandBuilder::getNewObject() {
  auto obj = std::make_unique<SiPixelQuality>();
  std::set<uint32_t> badDetIds;
  uint32_t id;

  edm::FileInPath pixelListPath(badPixelListFile_);
  std::ifstream pixelListFile;
  pixelListFile.open(pixelListPath.fullPath().c_str());
  if (!pixelListFile.is_open()) {
    throw cms::Exception("SiPhase2BadPixelsByHandBuilder")
        << "Could not open badPixelListFile: " << badPixelListFile_;
  }
  while (pixelListFile >> id) {
    badDetIds.insert(validateDetId(id));
  }

  edm::LogInfo("SiPhase2BadPixelsByHandBuilder")
      << "Writing " << badDetIds.size() << " disabled sensors to " << targetRecord_;

  for (uint32_t detId : badDetIds) {
    SiPixelQuality::disabledModuleType badModule;
    badModule.DetID = detId;
    badModule.errorType = 0;
    badModule.BadRocs = 65535;  // Ph1 relic, currently not used.
    obj->addDisabledModule(badModule);
    if (printdebug_) {
      edm::LogInfo("SiPhase2BadPixelsByHandBuilder") << "Added disabled DetId " << detId;
    }
  }

  edm::Service<cond::service::PoolDBOutputService> mydbservice;
  if (mydbservice.isAvailable()) {
    if (mydbservice->isNewTagRequest(targetRecord_)) {
      mydbservice->createOneIOV<SiPixelQuality>(*obj, mydbservice->beginOfTime(), targetRecord_);
    } else {
      mydbservice->appendOneIOV<SiPixelQuality>(*obj, mydbservice->currentTime(), targetRecord_);
    }
  } else {
    edm::LogError("SiPhase2BadPixelsByHandBuilder") << "PoolDBOutputService not available";
  }

  return obj;
}

void SiPhase2BadPixelsByHandBuilder::fillDescriptions(edm::ConfigurationDescriptions& descriptions) {
  edm::ParameterSetDescription desc;
  desc.setComment("Builds a SiPixelQuality payload from a hand-specified list of Phase-2 pixel-type DetIds.");
  ConditionDBWriter::fillPSetDescription(desc);
  desc.addUntracked<bool>("printDebug", false);
  desc.add<std::string>("badPixelListFile")
      ->setComment(
          "Path to a plain text file, one pixel-type sensor DetId per line, matching the type selected by "
          "Record (Inner Tracker pixel, or Outer Tracker PS-p)");
  descriptions.addWithDefaultLabel(desc);
}

//define this as a plug-in
#include "FWCore/PluginManager/interface/ModuleDef.h"
#include "FWCore/Framework/interface/MakerMacros.h"
DEFINE_FWK_MODULE(SiPhase2BadPixelsByHandBuilder);
