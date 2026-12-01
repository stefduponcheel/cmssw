import FWCore.ParameterSet.Config as cms
from FWCore.ParameterSet.VarParsing import VarParsing

options = VarParsing('analysis')
options.register('inputOTPixelList', 'CondTools/SiPhase2Tracker/data/bad_OT_pixel_sensors_example.txt',
                 VarParsing.multiplicity.singleton, VarParsing.varType.string, 'text file with one OT PS-p DetId per line')
options.register('inputITPixelList', 'CondTools/SiPhase2Tracker/data/bad_IT_pixel_sensors_example.txt',
                 VarParsing.multiplicity.singleton, VarParsing.varType.string, 'text file with one IT pixel DetId per line')
options.register('outputName', 'BadPixelsByHand_T35_v0.db',
                 VarParsing.multiplicity.singleton, VarParsing.varType.string, 'output sqlite file')
options.parseArguments()


process = cms.Process("WRITE")

process.load('Configuration.Geometry.GeometryExtendedRun4D121Reco_cff')
process.load('Configuration.StandardSequences.FrontierConditions_GlobalTag_cff')
from Configuration.AlCa.GlobalTag import GlobalTag
process.GlobalTag = GlobalTag(process.GlobalTag, 'auto:phase2_realistic_T35', '')

process.load('FWCore.MessageService.MessageLogger_cfi')
process.MessageLogger.cerr.enable = False
process.MessageLogger.SiPhase2BadPixelsByHandBuilder = dict()
process.MessageLogger.cout = cms.untracked.PSet(
    enable = cms.untracked.bool(True),
    enableStatistics = cms.untracked.bool(True),
    threshold = cms.untracked.string("INFO"),
    default = cms.untracked.PSet(limit = cms.untracked.int32(0)),
    FwkReport = cms.untracked.PSet(limit = cms.untracked.int32(-1), reportEvery = cms.untracked.int32(1000)),
    SiPhase2BadPixelsByHandBuilder = cms.untracked.PSet(limit = cms.untracked.int32(-1)),
)

process.source = cms.Source("EmptyIOVSource",
    timetype = cms.string('runnumber'),
    firstValue = cms.uint64(1),
    lastValue = cms.uint64(1),
    interval = cms.uint64(1)
)

process.PoolDBOutputService = cms.Service("PoolDBOutputService",
    DBParameters = cms.PSet(authenticationPath = cms.untracked.string('')),
    connect = cms.string('sqlite_file:' + options.outputName),
    toPut = cms.VPSet(
        cms.PSet(record = cms.string('SiPhase2OuterTrackerBadPixelRcd'), tag = cms.string('Phase2OTBadPixelsByHand_T35_v0')),
        cms.PSet(record = cms.string('SiPhase2InnerTrackerBadPixelRcd'), tag = cms.string('Phase2ITBadPixelsByHand_T35_v0')),
    )
)

process.otBadPixelsBuilder = cms.EDAnalyzer("SiPhase2BadPixelsByHandBuilder",
    Record = cms.string('SiPhase2OuterTrackerBadPixelRcd'),
    SinceAppendMode = cms.bool(True),
    IOVMode = cms.string('Run'),
    doStoreOnDB = cms.bool(True),
    badPixelListFile = cms.string(options.inputOTPixelList),
    printDebug = cms.untracked.bool(True),
)

process.itBadPixelsBuilder = cms.EDAnalyzer("SiPhase2BadPixelsByHandBuilder",
    Record = cms.string('SiPhase2InnerTrackerBadPixelRcd'),
    SinceAppendMode = cms.bool(True),
    IOVMode = cms.string('Run'),
    doStoreOnDB = cms.bool(True),
    badPixelListFile = cms.string(options.inputITPixelList),
    printDebug = cms.untracked.bool(True),
)

process.p = cms.Path(process.otBadPixelsBuilder + process.itBadPixelsBuilder)
