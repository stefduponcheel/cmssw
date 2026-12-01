 #!/bin/bash -ex
function die { echo $1: status $2 ; exit $2; }
TEST_DIR=$CMSSW_BASE/src/CondTools/SiPhase2Tracker/test
echo "test dir: $TEST_DIR"

printf "testing writing Phase2 Outer Tracker Lorentz Angle \n\n"
## need to be in order (don't read before writing)
cmsRun ${TEST_DIR}/SiPhase2OuterTrackerLorentzAngleWriter_cfg.py || die "Failure running SiPhase2OuterTrackerLorentzAngleWriter_cfg.py " $?
cmsRun ${TEST_DIR}/SiPhase2OuterTrackerLorentzAngleReader_cfg.py || die "Failure running SiPhase2OuterTrackerLorentzAngleReader_cfg.py " $?
cmsRun ${TEST_DIR}/SiPhase2OuterTrackerLorentzAngleReader_cfg.py fromESSource=True || die "Failure running SiPhase2OuterTrackerLorentzAngleReader_cfg.py fromESSource=True" $?

printf "testing writing Phase2 Outer Tracker Bad Strips \n\n"
## need to be in order (don't read before writing)
cmsRun ${TEST_DIR}/SiPhase2BadStripChannelBuilder_cfg.py algorithm=1 || die "Failure running SiPhase2BadStripChannelBuilder_cfg.py (naive)" $?
cmsRun ${TEST_DIR}/SiPhase2BadStripChannelBuilder_cfg.py algorithm=2 || die "Failure running SiPhase2BadStripChannelBuilder_cfg.py (random)" $?
cmsRun ${TEST_DIR}/SiPhase2BadStripChannelReader_cfg.py || die "Failure running SiPhase2BadStripChannelReader_cfg.py" $?
cmsRun ${TEST_DIR}/SiPhase2BadStripChannelReader_cfg.py fromESSource=True || die "Failure running SiPhase2BadStripChannelReader_cfg.py fromESSource=True" $?

printf "testing writing Phase2 Tracker Cabling Map (test) \n\n"
## need to be in order (don't read before writing)
cmsRun ${TEST_DIR}/DTCCablingMapTestProducer_write.py || die "Failure running DTCCablingMapTestProducer_write.py" $?
cmsRun ${TEST_DIR}/DTCCablingMapTestProducer_retrieve.py || die "Failure running DTCCablingMapTestProducer_retrieve.py" $?
cmsRun ${TEST_DIR}/DTCCablingMapTestProducer_dump.py || die "Failure running DTCCablingMapTestProducer_dump.py" $?

printf "testing writing Phase2 Tracker Cabling Map  \n\n"
## need to be in order (don't read before writing)
cmsRun ${TEST_DIR}/DTCCablingMapProducer_write.py || die "Failure running DTCCablingMapProducer_write.py" $?
cmsRun ${TEST_DIR}/DTCCablingMapProducer_retrieve.py || die "Failure running DTCCablingMapProducer_retrieve.py " $?
cmsRun ${TEST_DIR}/DTCCablingMapProducer_dump.py || die "Failure running DTCCablingMapProducer_dump.py" $?

printf "testing writing Phase2 Bad Pixels by hand (pixel-type DetIds: IT, and OT PS-p) \n\n"
## need to be in order (don't read before writing)
cmsRun ${TEST_DIR}/SiPhase2BadPixelsByHandBuilder_cfg.py outputName=BadPixels.db || die "Failure running SiPhase2BadPixelsByHandBuilder_cfg.py" $?
cmsRun ${TEST_DIR}/SiPhase2BadPixelsByHandReader_cfg.py outputName=BadPixels.db || die "Failure running SiPhase2BadPixelsByHandReader_cfg.py" $?

printf "testing writing Phase2 Bad Strips by hand (strip-type DetIds: OT SS and PS-s) \n\n"
## need to be in order (don't read before writing)
cmsRun ${TEST_DIR}/SiPhase2BadStripsByHandBuilder_cfg.py outputName=BadStrips.db || die "Failure running SiPhase2BadStripsByHandBuilder_cfg.py" $?
cmsRun ${TEST_DIR}/SiPhase2BadStripsByHandReader_cfg.py outputName=BadStrips.db || die "Failure running SiPhase2BadStripsByHandReader_cfg.py" $?
