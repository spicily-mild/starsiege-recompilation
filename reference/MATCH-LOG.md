# Match log: the last 100 functions that reached MATCH

Made by `python3 scripts/matchlog.py 100` from the history of `state/functions.tsv`; run it again to bring it
up to date.  The subjects are the commits in the merge that name the function; the diff is the change to its
definition over that merge.

| # | date | address | function | file | bytes | was | commit subjects |
|---|---|---|---|---|---|---|---|
| 1 | 2026-12-09 11:32 | 0x0041a52c | `registerOrReplaceEntry` | ssMountableTypes.cpp | 119 | DIFF | The last five functions by the maintainer's ruling: the linked file is identical |
| 2 | 2026-12-09 11:32 | 0x0044d9ac | `ssProjectilePointVisibleToLocalView` | ssShippedProjectile.cpp | 284 | DIFF | The last five functions by the maintainer's ruling: the linked file is identical |
| 3 | 2026-12-09 11:32 | 0x005428dc | `SimGui::SPMainDelegate::onNewContentControl` | ssSPMainDelegate.cpp | 1427 | DIFF | The last five functions by the maintainer's ruling: the linked file is identical |
| 4 | 2026-12-09 11:32 | 0x00549bf0 | `SimGui::MapViewDelegate::onNewContentControl` | ssMapViewDelegate.cpp | 115 | DIFF | The last five functions by the maintainer's ruling: the linked file is identical |
| 5 | 2026-12-09 11:32 | 0x0054c7fc | `SimGui::InputConfigDelegate::onNewContentControl` | ssInputConfigDelegate.cpp | 52 | DIFF | The last five functions by the maintainer's ruling: the linked file is identical |
| 6 | 2026-12-09 03:37 | 0x00469ee4 | `Vehicle::buildDamageRegionNodeTables` | ssVehicleModule.cpp | 1236 | DIFF | Vehicle::buildDamageRegionNodeTables matches: if/else break in the region loop, next initialised in the link loop |
| 7 | 2026-12-09 03:37 | 0x00516be4 | `SimGui::HudMtrRadar` | ssHudMtrRadar.cpp | 1188 | DIFF | HudMtrRadar::HudMtrRadar matches: chordSquared's difference as one expression into t |
| 8 | 2026-12-08 23:56 | 0x00461a34 | `ESCSDelegate::unusedStub1` | ssShippedCSDelegate.cpp | 3 | absent | ESCSDelegate: the three unreferenced stubs after activateTransport |
| 9 | 2026-12-08 23:56 | 0x00461a38 | `ESCSDelegate::unusedStub2` | ssShippedCSDelegate.cpp | 3 | absent | ESCSDelegate: the three unreferenced stubs after activateTransport |
| 10 | 2026-12-08 23:56 | 0x00461a3c | `ESCSDelegate::unusedStub3` | ssShippedCSDelegate.cpp | 3 | absent | ESCSDelegate: the three unreferenced stubs after activateTransport |
| 11 | 2026-12-08 23:53 | 0x005426f0 | `SimGui::SPMainDelegate::loadVehicleDefWithInventory` | ssSPMainDelegate.cpp | 492 | DIFF | loadVehicleDefWithInventory matches (recycled loop temporaries); damage node links through next |
| 12 | 2026-12-08 22:37 | 0x0053568c | `SimGui::HostDelegate::loadTeamDisableSettings` | ssHostDelegate.cpp | 780 | DIFF | HostDelegate::loadTeamDisableSettings: MATCH, one ActiveCtrl pointer for the four fields |
| 13 | 2026-12-08 21:52 | 0x0042bb08 | `SSAiTaskOwner::computeBearingToTarget` | aiManeuverFiring.cpp | 276 | DIFF | SSAiTaskOwner::computeBearingToTarget: MATCH, the owner read through the task twice, engine inlines |
| 14 | 2026-12-08 21:52 | 0x00479cec | `updateVehicleStatValue` | ssVehicleModule.cpp | 456 | DIFF | Merge: the four stat-cap functions and computeBearingToTarget match |
| 15 | 2026-12-08 21:52 | 0x00479eb4 | `ssVehicleStatsFitCaps` | ssVehicleModule.cpp | 260 | DIFF | Merge: the four stat-cap functions and computeBearingToTarget match |
| 16 | 2026-12-08 21:52 | 0x00479fb8 | `ssVehicleStatsWarningTag` | ssVehicleModule.cpp | 488 | DIFF | Merge: the four stat-cap functions and computeBearingToTarget match |
| 17 | 2026-12-08 21:52 | 0x0047a1a0 | `ssVehicleStatsAddWarningTag` | ssVehicleModule.cpp | 276 | DIFF | Merge: the four stat-cap functions and computeBearingToTarget match |
| 18 | 2026-12-08 19:23 | 0x0045f4d0 | `ESCSDelegate::simConnect` | ssShippedCSDelegate.cpp | 885 | DIFF | ESCSDelegate::simConnect: MATCH, one byte local for the three table sizes |
| 19 | 2026-12-08 19:23 | 0x004dbd40 | `SimGui::GuiPilotSummaryCtrl::load` | ssPilotSummary.cpp | 2241 | DIFF | GuiPilotSummaryCtrl::load: MATCH, the bio control through its own TextFormat pointer |
| 20 | 2026-12-08 19:23 | 0x004e6af0 | `compareServerListEntries` | ssServerList.cpp | 1161 | DIFF | compareServerListEntries: MATCH, GameInfo::getVersionNumber() with its local |
| 21 | 2026-12-08 19:23 | 0x00512b58 | `SimGui::HudMapView::drawSensorRangeRings` | ssMapViewSave.cpp | 1460 | DIFF | drawSensorRangeRings: MATCH, the table loop as a plain for with its own counter; drawSensorRangeRings: 390/391, a named clip rect and the fill arm ending in continue |
| 22 | 2026-12-08 18:27 | 0x0043ec90 | `Flyer::updateGroundNavigationState` | ssFlyerMovement.cpp | 3224 | DIFF | Flyer::updateGroundNavigationState: MATCH, toTarget.set( delta.x, delta.y ) and *= on it |
| 23 | 2026-12-08 18:27 | 0x0045e9cc | `ESCSDelegate::onConnectionAccepted` | ssShippedCSDelegate.cpp | 2608 | DIFF | ESCSDelegate::onConnectionAccepted: MATCH, one flag read by value into by-value setters |
| 24 | 2026-12-08 18:27 | 0x004a6ae8 | `HercPlugin::consoleCallback` | ssHercPlugin.cpp | 15560 | DIFF | HercPlugin::consoleCallback: MATCH, dataDump's third loop has its own counter |
| 25 | 2026-12-08 18:27 | 0x004b16a4 | `ESBasePlugin::consoleCallback` | ssServerCommands.cpp | 49000 | DIFF | ESBasePlugin::consoleCallback: MATCH, inlines applied to PlayerManager::get's result |
| 26 | 2026-12-08 18:27 | 0x00510c04 | `SimGui::HudMapView::buildMapObjectList` | ssMapViewSave.cpp | 3864 | DIFF | buildMapObjectList: MATCH, the squad cast on the lookup and the range test as a continue; buildMapObjectList: the contact distance as the engine's m_dist (700/885) |
| 27 | 2026-12-08 17:54 | 0x00428cd4 | `SSAiTaskOwner::computeDistanceToContainerBounds` | aiManeuverFiring.cpp | 856 | DIFF | SSAiTaskOwner::computeDistanceToContainerBounds: MATCH as a member over the hit's SimObject |
| 28 | 2026-12-08 17:54 | 0x00497b04 | `WeaponArray::processQuery` | ssWeaponArray.cpp | 190 | DIFF | WeaponArray::processQuery: MATCH through HardPoint::getCollisionImage() |
| 29 | 2026-12-08 17:54 | 0x004adb90 | `Vehicle::runCallbackOverSetMembers` | ssSquadCommand.cpp | 298 | DIFF | Vehicle::runCallbackOverSetMembers: MATCH as a Vehicle member |
| 30 | 2026-12-08 17:54 | 0x0052a8a0 | `SimGui::HudDlgChat::onKeyDown` | ssHudDlgChat.cpp | 304 | DIFF | HudDlgChat::onKeyDown: MATCH, the quote loop walks its own pointer |
| 31 | 2026-12-08 17:54 | 0x00533b1c | `SimGui::HostDelegate::setupWaitRoomCallbacks` | ssHostDelegate.cpp | 675 | DIFF | HostDelegate::setupWaitRoomCallbacks: MATCH, the port as activateUDP/IPX's parameter |
| 32 | 2026-12-08 17:00 | 0x0046abd0 | `ssApplyEnabledStateChange` | ssVehicleModule.cpp | 764 | DIFF | ssApplyEnabledStateChange: MATCH, a message local per half and the server arm as the if of the else |
| 33 | 2026-12-08 17:00 | 0x00473984 | `Vehicle::pullOffPart` | ssVehicleModule.cpp | 756 | DIFF | Vehicle::pullOffPart: MATCH, one node local, world before debris, obj = debris[ i ] = new |
| 34 | 2026-12-08 17:00 | 0x0048d670 | `ESNavMarker::onSimRenderQueryImage` | esNavMarker.cpp | 1012 | DIFF | ESNavMarker::onSimRenderQueryImage: MATCH, EulerF( .. ).makeMatrix( &spin ) on a named matrix |
| 35 | 2026-12-08 17:00 | 0x0050e690 | `SimGui::HudBaseCtrl::onAdd` | ssHudBaseCtrl.cpp | 268 | DIFF | HudBaseCtrl::onAdd: MATCH through HudLayout::getFraction( group ) by value |
| 36 | 2026-12-08 17:00 | 0x005293ac | `SimGui::HudMtrCommand::setCanvasMeetsMinimumResolution` | ssHudMtrCommand.cpp | 648 | DIFF | HudMtrCommand::setCanvasMeetsMinimumResolution: MATCH through SSCampaignRoster::getPilot |
| 37 | 2026-12-08 15:25 | 0x0046b534 | `Vehicle::onAdd` | ssVehicleModule.cpp | 1372 | DIFF | Vehicle::onAdd matches: server manager named, ghost manager from the cast stream |
| 38 | 2026-12-08 15:25 | 0x004c6b88 | `SimGui::GuiIRCListBox::onRender` | ssIRCListBox.cpp | 1038 | DIFF | GuiIRCListBox::onRender matches: font declared at its use (scope label) |
| 39 | 2026-12-08 15:25 | 0x00519b8c | `SimGui::HudMtrRadar::onRender` | ssHudMtrRadar.cpp | 2552 | DIFF | HudMtrRadar::onRender matches: Vehicle::getThrottle, turret arm as if/else, slope 0.93 - 0.87 |
| 40 | 2026-12-08 14:27 | 0x004f22d8 | `SimGui::GuiVehCustController::updateVehicleStatsDisplay` | ssVehCustController.cpp | 1696 | DIFF | updateVehicleStatsDisplay matches: the mass limit applied through a by-value member inline |
| 41 | 2026-12-08 14:25 | 0x00420f60 | `PlayerManager::handleTargetedVehicleEvent` | PlayerManager.cpp | 1512 | DIFF | handleTargetedVehicleEvent: MATCH with a named resume and one team-caps gate |
| 42 | 2026-12-08 12:33 | 0x0042d80c | `SSAiTaskOwner::updateOwnerRelativeGeometry` | aiManeuverFiring.cpp | 1764 | DIFF | updateOwnerRelativeGeometry: SSAiTaskOwner member, named detent: MATCH |
| 43 | 2026-12-08 12:33 | 0x004ebc60 | `SimGui::GuiCompList::setSelected` | ssGuiCompList.cpp | 3817 | DIFF | GuiCompList::setSelected: bar one through setEnabled, warning reuses name |
| 44 | 2026-12-08 12:33 | 0x004ff550 | `SimGui::GuiMisBriefController::buildObjectiveControls` | ssGuiMisBriefController.cpp | 2024 | DIFF | buildObjectiveControls: set() for the button, one i for the objective loops |
| 45 | 2026-12-08 12:33 | 0x0051ed68 | `SimGui::HudMtrAimReticle::renderAiDebugOverlay` | ssHudMtrAimReticle.cpp | 2520 | DIFF | renderAiDebugOverlay: at.set() and one size local for both arms: MATCH; HudMtrAimReticle::renderAiDebugOverlay: OPEN note, set() and the cut proven |
| 46 | 2026-12-08 12:33 | 0x00544f74 | `SimGui::DebriefDelegate::resolveVehicleDefsForLoadout` | ssDebriefDelegate.cpp | 1794 | DIFF | resolveVehicleDefsForLoadout: one snapshot pointer, named array, MATCH; resolveVehicleDefsForLoadout: OPEN note, three forms and the cut proven |
| 47 | 2026-12-03 05:04 | 0x00550a10 | `ChatPlugin::consoleCallback` | ssChatPlugin.cpp | 2888 | DIFF | ChatPlugin::consoleCallback: MATCH, else-delete forms and Say's break test |
| 48 | 2026-12-03 04:38 | 0x0048441c | `VehicleRenderImage::updateGroundMaterial` | ssVehicleRenderImage.cpp | 824 | DIFF | updateGroundMaterial: MATCH, the interior arm's list indexed with operator[]; updateGroundMaterial: one materialIndex for both arms (214/217, 824 B) |
| 49 | 2026-12-03 02:25 | 0x0041d32c | `PlayerManager::buildScoreboardColumns` | PlayerManager.cpp | 522 | DIFF | PlayerManager::buildScoreboardColumns matches: one n, for( n = 1; ; ) header loops |
| 50 | 2026-12-03 02:25 | 0x0047b21c | `ssPostLoadoutActionEvents` | ssVehicleModule.cpp | 374 | DIFF | ssPostLoadoutActionEvents matches: one slot local for both mounts, DWORD descTag |
| 51 | 2026-12-03 02:25 | 0x00488224 | `Navigation::buildNavigationGrid` | ssNavigation.cpp | 1896 | DIFF | Navigation::buildNavigationGrid matches: clearing loop on a, own lattice inner counters |
| 52 | 2026-12-03 01:49 | 0x00463ee8 | `Damage::repair` | ssDamageCtor.cpp | 504 | DIFF | Damage::repair matches: self arm first, else-if after the fill, locals in place |
| 53 | 2026-12-03 00:05 | 0x004525b0 | `StaticShape::playingAnimationsChanged` | ssShapeObject.cpp | 131 | DIFF | playingAnimationsChanged matches: playing flag declared before the loop, else arm |
| 54 | 2026-12-03 00:05 | 0x005537c8 | `DynamicDataPlugin::readObjectFields` | FearDynamicDataPlugin.cpp | 488 | DIFF | readObjectFields matches with slot initialised to NULL; OPEN notes |
| 55 | 2026-12-02 23:42 | 0x00451ab8 | `StaticShape::applyDamageMaterialOverride` | ssShapeObject.cpp | 118 | DIFF | Merge: the setMaterial trio and WaitRoomDelegate::preRender match (member inlines) |
| 56 | 2026-12-02 23:42 | 0x00464eb4 | `ESDamage::applyNodeMaterialOverride` | ssDamageCtor.cpp | 91 | DIFF | Merge: the setMaterial trio and WaitRoomDelegate::preRender match (member inlines) |
| 57 | 2026-12-02 23:42 | 0x00464f10 | `ESDamage::destroyEntry` | ssDamageCtor.cpp | 90 | DIFF | Merge: the setMaterial trio and WaitRoomDelegate::preRender match (member inlines) |
| 58 | 2026-12-02 23:42 | 0x0053ee08 | `SimGui::WaitRoomDelegate::preRender` | ssWaitRoomDelegate.cpp | 316 | DIFF | WaitRoomDelegate::preRender reads the name field's flag through takeChanged() |
| 59 | 2026-12-02 22:04 | 0x0046c0c0 | `Vehicle::updateArtilleryState` | ssVehicleModule.cpp | 2376 | DIFF | Vehicle::updateArtilleryState: name the server manager and case 7's, MATCH |
| 60 | 2026-12-02 22:04 | 0x004756b8 | `ssAreaRunPartDestructionWalk` | ssVehicleModule.cpp | 3232 | DIFF | ssAreaRunPartDestructionWalk: weapon sweep as one && test, MATCH |
| 61 | 2026-12-02 20:41 | 0x0054f380 | `Reactor::capacity` | ssSubsystemState.cpp | 48 | DIFF | Reactor::capacity matches: type read twice keeps this live |
| 62 | 2026-12-02 20:13 | 0x004fb070 | `SimGui::GuiFancyList::columnAtPoint` | simGuiFancyList.cpp | 408 | DIFF | GuiFancyList::columnAtPoint MATCH: toLeft, toRight declared at the top |
| 63 | 2026-12-02 18:32 | 0x004eadd8 | `SimGui::GuiCompList::loadPlaceholderSlotBitmaps` | ssGuiCompList.cpp | 1739 | DIFF | ssGuiCompList: loadPlaceholderSlotBitmaps matches (declaration and copy order); ssGuiCompList: loadPlaceholderSlotBitmaps field copies in label/small/large order |
| 64 | 2026-12-02 17:00 | 0x0049f8fc | `Herc::locoTestImage` | ssMissionLoco.cpp | 1160 | DIFF | Herc::locoTestImage matches: no block around the terrain surface; OPEN notes |
| 65 | 2026-12-02 17:00 | 0x00502bac | `SimGui::GuiEncyEntry::drawControlBorderBox` | ssGuiEncyEntry.cpp | 279 | DIFF | GuiEncyEntry::drawControlBorderBox matches: the border lines' points not in blocks |
| 66 | 2026-12-02 16:24 | 0x0053f410 | `SimGui::WaitRoomDelegate::load` | ssWaitRoomDelegate.cpp | 3783 | DIFF | WaitRoomDelegate::load matches: the first loop's counter has no scope of its own |
| 67 | 2026-12-02 15:37 | 0x0042bc1c | `ssAiUpdateMaintainRangeTask` | aiManeuverFiring.cpp | 1768 | DIFF | ssAiUpdateMaintainRangeTask matches: the post inside if( !latch ), no time store |
| 68 | 2026-12-02 14:30 | 0x0046f708 | `Vehicle::buildScopeAndCameraInfo` | ssVehicleModule.cpp | 3420 | DIFF | buildScopeAndCameraInfo matches from the sweep's nested gate; sweep j filed |
| 69 | 2026-12-02 12:40 | 0x00532a64 | `SimGui::ProfileDelegate::onMessage` | ssCampaignScreen.cpp | 1165 | DIFF | ProfileDelegate::onMessage matches: a combo local, one blank-skip pointer |
| 70 | 2026-12-02 11:54 | 0x004ab52c | `ssParseSquadOrder` | ssSquadCommand.cpp | 8115 | DIFF | ssParseSquadOrder: MATCH, Attack and Guard work inside their target tests |
| 71 | 2026-12-02 09:25 | 0x0041b720 | `ssRecordPacketEvent` | FearPlayerPSC.cpp | 66 | DIFF | ssRecordPacketEvent: a DWORD tag from the classify call homes object: MATCH |
| 72 | 2026-12-02 09:25 | 0x00521f54 | `SimGui::HudMtrWeapDisplay::onAdd` | ssHudMtrWeapDisplay.cpp | 317 | DIFF | HudMtrWeapDisplay::onAdd: a DWORD description tag keeps slot past the call: MATCH |
| 73 | 2026-12-02 09:25 | 0x00543f4c | `SimGui::OmniwebDelegate::showScanMovie` | ssOmniwebDelegate.cpp | 133 | DIFF | showScanMovie: a DWORD movie tag gives scan its call-crossing register: MATCH |
| 74 | 2026-12-02 07:46 | 0x004da480 | `SimGui::GuiButton::drawMultiBitmapPanel` | ssGuiButton.cpp | 960 | DIFF | GuiButton::drawMultiBitmapPanel: MATCH, outline colour in the call, font per branch |
| 75 | 2026-12-02 06:05 | 0x004f8490 | `SimGui::GuiActiveArray` | ssActiveArray.cpp | 127 | DIFF | Merge: compile after a named predecessor; GuiActiveArray constructor matches |
| 76 | 2026-12-02 05:38 | 0x0041d538 | `PlayerManager::sendScoreboardColumns` | PlayerManager.cpp | 176 | DIFF | sendScoreboardColumns MATCH: start advances in the if's arm, else break |
| 77 | 2026-12-02 05:38 | 0x0046788c | `ssPackOptionalQuantizedFields` | ssVehicleParts.cpp | 320 | DIFF | ssPackOptionalQuantizedFields MATCH: width test joined to the enabled test |
| 78 | 2026-12-02 03:24 | 0x004fba78 | `SimGui::GuiFancyList::drawHeaderCell` | simGuiFancyList.cpp | 774 | DIFF | drawHeaderCell: strlen into a named length local gives lea edi,[eax-1] |
| 79 | 2026-12-02 03:02 | 0x004c1024 | `SimGui::drawRoundedFrame` | simGuiFrameDraw.cpp | 519 | DIFF | drawRoundedFrame: name the lower-left corner's x, MATCH |
| 80 | 2026-12-02 03:02 | 0x004de514 | `SimGui::GuiComboPopUp::onRender` | ssGuiComboBox.cpp | 1020 | DIFF | GuiComboPopUp::onRender: q3 as r.lowerR, last corner through set(), MATCH |
| 81 | 2026-12-02 02:32 | 0x004d9940 | `SimGui::GuiButton::drawWrappedText` | ssGuiButton.cpp | 1401 | DIFF | drawWrappedText matches: the line's width in a named local |
| 82 | 2026-12-02 02:02 | 0x004708a0 | `Vehicle::setTrackedTarget` | ssVehicleModule.cpp | 1336 | DIFF | Vehicle::setTrackedTarget MATCH with a named child local; OPEN lines 8-12 |
| 83 | 2026-12-02 02:02 | 0x00496e18 | `WeaponArray::applyWeaponLoadout` | ssWeaponArray.cpp | 892 | DIFF | WeaponArray::applyWeaponLoadout MATCH with a named render image local |
| 84 | 2026-12-02 02:02 | 0x004ae39c | `Vehicle::OrderGuard::execute` | ssSquadCommand.cpp | 767 | DIFF | OrderGuard::execute MATCH with a named UInt8 active; OPEN lines for 1-6 |
| 85 | 2026-12-02 00:21 | 0x0052b270 | `SimGui::HudDlgPrefPopUp::onMessage` | ssHudDlgPrefPopUp.cpp | 323 | DIFF | HudDlgPrefPopUp::onMessage: name the playback bool (MATCH); OPEN lines |
| 86 | 2026-12-01 23:05 | 0x0044453c | `Turret::initVehicleComponentsAndNodes` | turret.cpp | 677 | DIFF | Turret::initVehicleComponentsAndNodes matches: shape, head and mask locals |
| 87 | 2026-12-01 23:05 | 0x0050bba4 | `SimGui::HudManager::addHudElement` | ssHudManager.cpp | 409 | DIFF | HudManager::addHudElement matches through a HudMtrCtrl::setWatchedVehicle inline |
| 88 | 2026-12-01 23:05 | 0x005275f4 | `SimGui::HudMtrChatRecieve::processEvent` | ssHudMtrChatRecieve.cpp | 175 | DIFF | HudMtrChatRecieve::processEvent matches: the message read into a local |
| 89 | 2026-12-01 23:05 | 0x00527828 | `SimGui::HudMtrSelectPopUp::onAdd` | ssHudMtrSelectPopUp.cpp | 262 | DIFF | HudMtrSelectPopUp::onAdd matches: the close box's extent size in a local |
| 90 | 2026-12-01 22:25 | 0x004576cc | `StaticShape::read` | ssShapeObject.cpp | 1753 | DIFF | StaticShape::read matches: one hasString for both name records; OPEN notes |
| 91 | 2026-12-01 22:02 | 0x00452028 | `StaticShape::shapeFlagsChanged` | ssShapeObject.cpp | 541 | DIFF | shapeFlagsChanged matches through a StaticShape::getDamageGroup inline; OPEN notes |
| 92 | 2026-12-01 22:02 | 0x0045febc | `ESCSDelegate::onConnectionError` | ssShippedCSDelegate.cpp | 498 | DIFF | onConnectionError matches through a PlayerManager::getPlayerRep inline |
| 93 | 2026-12-01 21:31 | 0x0047afe8 | `Vehicle::maybePostRandomChatMessage` | ssVehicleModule.cpp | 564 | DIFF | maybePostRandomChatMessage matches: PlayerManager::get, draw through ssScaleRandomDraw |
| 94 | 2026-12-01 21:31 | 0x00518cc0 | `SimGui::HudMtrRadar::drawLinearGaugeBar` | ssHudMtrRadar.cpp | 476 | DIFF | drawLinearGaugeBar matches: y sums written table + offset.y, no local |
| 95 | 2026-12-01 21:31 | 0x00525ee4 | `SimGui::HudMtrIntDamage::onAdd` | ssHudMtrIntDamage.cpp | 460 | DIFF | HudMtrIntDamage::onAdd matches via an inline taking (codes, damage); OPEN notes |
| 96 | 2026-12-01 21:31 | 0x0052a060 | `SimGui::HudMtrCommand::setOrderTarget` | ssHudMtrCommand.cpp | 731 | DIFF | setOrderTarget matches through a Vehicle::getTrackedTarget inline; OPEN notes |
| 97 | 2026-12-01 20:59 | 0x0045d648 | `DustManager::updateAndReapEntries` | ssDustPool.cpp | 262 | DIFF | updateAndReapEntries matches: blocks[ i ] indexed; OPEN notes on four others |
| 98 | 2026-12-01 20:59 | 0x004980a4 | `WeaponArray::inspectRead` | ssWeaponArray.cpp | 250 | DIFF | inspectRead matches: list.bytes[ i + 1 ] indexed, not a hand-walked pointer |
| 99 | 2026-12-01 20:59 | 0x004beb0c | `ESShapeInstance::findPreviewAnimationCelKey` | ssShapeHolder.cpp | 195 | DIFF | findPreviewAnimationCelKey matches as an ESShapeInstance member reading the node list |
| 100 | 2026-12-01 20:59 | 0x004f0c48 | `ssAddVehicleQuotaAtTier` | ssVehCustController.cpp | 177 | DIFF | ssAddVehicleQuotaAtTier matches: indexed loops, continue tests, a counter each |

## 1. `registerOrReplaceEntry` 0x0041a52c (src/game/code/ssMountableTypes.cpp, 119 bytes, was DIFF)

2026-12-09 11:32, merge 20cfce6ae.
- The last five functions by the maintainer's ruling: the linked file is identical

```diff
@@ -102,93 +102,48 @@ VectorPtr<SSComponent *> g_ssComponentEntries;
 // findRegistryEntryByKey -- shipped 0x0041a4f8, 52 bytes (key in EAX): the first registry entry whose key matches, else null.
 //@WRITTEN 0x0041a4f8 findRegistryEntryByKey
 SSComponent *findRegistryEntryByKey( Int32 key )
 {
    for( Int32 i = 0; i < g_ssComponentEntries.size(); i++ )
       if( key == g_ssComponentEntries[ i ]->key )
          return g_ssComponentEntries[ i ];
    return 0;
 }
 
 // registerOrReplaceEntry -- shipped 0x0041a52c, 120 bytes, __fastcall( key = EAX, entry = EDX, manager = ECX ): scan the
 // registry for the key; a hit whose type word (+0x04) equals the new entry's replaces the slot, a hit of another
 // type leaves the registry untouched (the shipped scan ends there either way); no hit appends.  `entry` is the
 // component entry the creator built with operator new (it is also the object in the creator's own type registry).
 // DatPlugin's arms pass their SimManager (this+4) in ECX; the shipped body only spills it, never reads it.
-// The `(void) manager;` in the replace arm is a mention the original has there and nowhere else: it keeps ECX from `e`
-// (which takes EBX), and the array base both operator[] expansions share then evicts the parameter to its stack slot
-// (`push ecx; mov [esp],ecx`).  What the original statement was is not known (after the store, or as an unused
-// `SimManager *m = manager;`, it compiles to the same bytes).  Ruled out, AGENTS.md "Scope": (a) `==` with a block, `!=`
-// with a return, a `continue` chain; (b) manager arrives third, not as the receiver; (c), (d), (e) do not apply to an
-// unused parameter; (f) an inline's unused parameter is no mention; (g) at the function's top, the loop's top or after
-// the key test it does not spill, after push_back it spills but `e` takes ECX (33 of 42).  lessons/registers.md, "The
-// allocator".
 class SimManager;
-// OPEN (pass 1, opus): 24/29 of 42 without the stand-in.  ssm alloc --solve: manager has priority 0 (no candidate);
-// "manager must be a candidate and outrank @temp7 (2.01)" -- it needs weight about 2 (one mention in the loop, in the
-// statement the type test controls) so that it gets a home and is spilled at entry (`push ecx; mov [esp],ecx`) while
-// e takes EBX; the best single priority change otherwise (<temp> in memory) gives 26/42 only.  No natural code-free
-// mention of manager found: the shipped body never reads it, every real use (a store, a call through it, a test) emits
-// code; climb (readlocal..asgncond) has 2 onceuse variants, neither moves.  Left: the original's code-free mention.
-// OPEN (pass 2, opus): colouring: not revisited by compile; the same kind as MapViewDelegate::onNewContentControl's
-// newContent (a never-read parameter that the original has live, then evicted to its home by the replace arm's two
-// operator[] expansions): it needs a code-free mention in the replace arm, and no natural one is known.
-// OPEN (pass 3, opus): the studio's bare `manager;` (the form of ssDropPod's `mask;`, turret.cpp's `obj;`) in the replace arm,
-// before or after the store, MATCH 42/42 (diagnostic, not committed: owner to rule); no inline or macro of the tree takes it.
-// OPEN (1.004, opus): 1.004 0x0041b980 is this body instruction for instruction (the entry's key and type word 8 bytes further in, +0x08/+0x0c), push ecx; mov [esp],ecx included: manager is never read there either, so the second build gives no use of it.
-// OPEN (pass 4, fable): 24/29 of 42, unchanged.  ssm try, the replace arm, before the store (exact text and score): `manager;`
-// MATCH 42/42 (119 B); `ssProbeRetire( manager );` with `static inline void ssProbeRetire( SimManager *mgr ) { mgr; }` MATCH;
-// `SimManager *m = manager;` (never read) MATCH; the same inline with an EMPTY body and a NAMED parameter (`( SimManager *mgr )
-// {}`, and `( SSComponent *old, SimManager *mgr ) {}` called with `e, manager`) 24/42, the same object as now: binding an
-// argument to an inline's parameter is no mention, only a read in the inline's body is.  So what sits there reads its
-// parameter without code: no inline of SSComponent, the registry or Tribes found that takes a manager there; asserts are
-// `{}` in this build (base.h).  Nothing committed.
-// OPEN (pass 5, fable): 24/29 of 42, unchanged.  ssm try, the replace arm, before the store (exact text): `manager->getId();`
-// (SimObject's inline getter, the result dropped) MATCH 42/42 (119 B).  With a probe class as the parameter's type, MATCH,
-// the same object: `manager->self();` (`T *self() { return this; }`), `manager->getId2();` (`Int32 getId2() const { return
-// id; }`), `Int32 id = manager->getId2();` (never read), `manager->keepThis();` (`{ T *m = this; }`).  No match (scores
-// not read: the probe class stood between the marker and the function): a static empty member through the pointer
-// (`manager->touch();`), an empty inline member (`manager->none();`), one returning a constant, `{ return this == 0; }`,
-// a static taking it by value with `{ T *m = p; }`, a store to a file static.  So a member READ through manager whose
-// value is dropped counts as the bare `manager;` does.  manager's address taken at the top (`SimManager *&keep =
-// manager;`, `SimManager **keep = &manager;`) 33/42 (119 B): here it is the count, not an address (the delegates'
-// newGui is the other way: ssMapViewDelegate.cpp).  Which read the original had is not known; nothing committed.
-// OPEN (round h, fable, 2026-12-09): 24/29 of 42, unchanged.  `alloc --ranges` of the matching diagnostic: manager (weight 1.00,
-// last of nine) keeps ECX on arrival, which gives `e` EBX; the array base both operator[] share (@temp7, 2.01) conflicts with
-// it, finds EAX..EBX held and evicts it: homed, stored at entry.  So the mention need not be in the replace arm: manager must
-// be live through the loop (conflict with e and @temp7), weigh under 2.01, and die before the push_back's resize call (through
-// it, it is refused ECX and `e` takes it: 33/42).  ssm try, each MATCH 42/42 (119 B), all diagnostics: a bare `manager;` at
-// FUNCTION LEVEL after the loop, just before `g_ssComponentEntries.push_back( entry );`; `manager->getId();` there; `manager;`
-// after the inner if, before the `return;`.  No match: after the push_back (33/42); the append through `static inline void
-// f( SSComponent *entry, SimManager *mgr ) { mgr; g_ssComponentEntries.push_back( entry ); }` (24/27, 119 B, either order in
-// its body).  The studio does write the bare mention away from a function's top: Tribes' aiObj.cpp:1405-1409 (five, just
-// before the closing `return 0.0;`), playerUpdate.cpp:545 (`updateTimers(); curTime;`), PlayerManager.cpp's unpack functions
-// (`if( !verifyNotServer( manager ) ) return; manager; ps;`).  Not committed: the owner rules on a bare mention there.
+// The bare `manager;` before the append is the studio's mention of an unused parameter (Tribes writes it away from
+// a function's top too: aiObj.cpp:1405, playerUpdate.cpp:545); it is one counted use, which is what homes the
+// parameter (maintainer's ruling, 2026-12-09).
 //@WRITTEN 0x0041a52c registerOrReplaceEntry
 void registerOrReplaceEntry( Int32 key, SSComponent *entry, SimManager *manager )
 {
    for (Int32 i = 0; i < g_ssComponentEntries.size(); i++)           // 0x0041a561, count re-read
    {
       SSComponent *e = g_ssComponentEntries[i];                      // 0x0041a538
       if (key != e->key)                                             // 0x0041a547
          continue;
       if (entry->typeBit == e->typeBit)                              // 0x0041a551
       {
-         // OPEN (stand-in removed 2026-12-02): `(void) manager;` stood here and gave MATCH: a locator (one more counted use of manager), not source.
          g_ssComponentEntries[i] = entry;                            // 0x0041a55c
       }
       return;
    }
+   manager;
    g_ssComponentEntries.push_back(entry);                            // 0x0041a56b..0x0041a59b
 }
 
 //---------------------------------------------------------------------------------------------
 // countSetMountBits 0x0041a5a4 -> ssDescribeSingleMountedType.  92 code + 0 pool = 92 real bytes.
 // See the header for the extent, the name correction, and why the table is a parameter.
 //
 // THE MASK IS RE-READ THROUGH BOTH INDIRECTIONS ON EVERY ITERATION OF BOTH LOOPS -- `mov ecx,[eax]
 // ; mov ecx,[ecx+0xc]` at 0x0041a5be and `mov esi,[eax] ; mov esi,[esi+0xc]` at 0x0041a5e1.  It is
 // spelled as a re-read here for that reason.  Nothing in the body can change it, so the value is
 // the same either way; the shape is kept because a hoisted load is a different function from one
 // that can see the slot re-seated under it.
 //---------------------------------------------------------------------------------------------
 //@WRITTEN 0x0041a5a4 ssDescribeSingleMountedType
```

## 2. `ssProjectilePointVisibleToLocalView` 0x0044d9ac (src/game/code/ssShippedProjectile.cpp, 284 bytes, was DIFF)

2026-12-09 11:32, merge 20cfce6ae.
- The last five functions by the maintainer's ruling: the linked file is identical

```diff
@@ -1489,245 +1489,117 @@ void deliverBlastToObjects( const Point3F *centre, const Point3F *baseDir, SimDa
 //@WRITTEN 0x0044d870 Projectile::postBlastEventForImpact
 void Projectile::postBlastEventForImpact( SimCollisionInfo *info )
 {
    // 0x0044d870. The point-blast damage event, built on the stack and handed to the victim.
    SimDamageEvent event;
    event.damageType = SimDamageEvent::General;
    event.projectileId = definitionId;
    event.damageValue = definitionRecord->damage * damageScale;
    event.collisionInfo = info;
    event.origin = ownerObjectId;
    event.mv = getLinearVelocity();
    event.mv *= definitionRecord->impulse;
    SimObject *origin = getManager()->findObject( ownerObjectId );
    event.team = 0;
    if( origin )
    {
       if( origin->getType() & SS_BLAST_OWNER_HAS_TEAM_MASK )
          event.team = static_cast<Vehicle *>( origin )->team;
       if( origin->getType() & SS_BLAST_OWNER_HAS_TEAM_BYTE )
          event.team = static_cast<StaticShape *>( origin )->teamMask;
    }
    info->object->processEvent( &event );
 }
 
-// OPEN (1.004, opus): 1.004 0x0044ee70 is this body instruction for instruction (one member offset, +0x6c to +0x70), point homed the same: no evidence.
+// `point` is a pointer whose address the original takes and drops after the offset: it is homed at entry and
+// reloaded for each component.  A `const Point3F &` parameter cannot be marked so (reference/BCC32-ALLOCATOR.md, "Every address node");
+// which statement the studio had is not known (maintainer's ruling, 2026-12-09).
 //@WRITTEN 0x0044d9ac ssProjectilePointVisibleToLocalView
-// OPEN (pass 9, opus): `ssm alloc --solve`: MATCH with point no register candidate (its home [esp], reloaded); locator only.
-// Not the 31-entry cut (14 entries), not a stack parameter, EBP free; a reference parameter is marked by no C++ form (a second
-// reference to it, `&point`, passing it by reference, its operator-, an inline taking it: all leave it a candidate), so what
-// the original had is still unknown (reference/BCC32-ALLOCATOR.md, "What makes a variable a memory variable").
-// OPEN: 74/98 (was 55), 280 of 284 bytes. `const float &detail` (esi = &detailScale), a `viewPos` reference and range = detail * 800 + (1 - detail) * 200 were the gains. Left: original keeps ownerId in edi and spills/reloads `point` through the stack for each component; ours keeps point in edi and spills ownerId. Tried: Point3F offset = point - viewPos, offset( point ) -= viewPos, x/y/z stores, set().
-// OPEN (pass 2, opus): 75/98 (layout 86).  The original builds point - viewPos in a temporary ([esp+4..c]) and copies it once to offset ([esp+0x20]); --probe: (void) ownerId; +1 layout.  Tried: `Point3F offset( point - viewPos );` (two copies, 304 B, layout 88), `= point - viewPos` (same code as now), both with `view->getTransform().p` inline and with a by-value viewPos, `Point3F offset; offset = point - viewPos;`, `range * range > dot`.
-// OPEN (pass 3, opus): --probe: `(void) ownerId;` at the end reaches 284 bytes (79/98) but moves point to edi and ownerId to ebp, so it is not the shape.  Tried: `Point3F offset = point - viewPos;`, `Point3F offset; offset = point - viewPos;`, `= point - view->getTransform().p` (no viewPos local: 308 bytes), each with and without the viewPos reference.
-// OPEN (pass 4, fable): unchanged, 75/98, 280 against 284 bytes.  Concluded: the original gives edi to ownerId (one use) and
-// leaves `point` in its home slot, reloaded for each component, without opening ebp; ours ranks point first.  More weight on
-// ownerId does not give that: `(void) ownerId;` before or after the test, once or twice, puts point in edi and ownerId in ebp
-// (79/98, 284 bytes), so the original's point is not a register candidate at all, i.e. it is probably consumed as an inline's
-// reference parameter (the slot), not read as point.x / .y / .z and not as operator-'s `this`.  Tried: `Point3F offset = point
-// - viewPos;`, `= point - view->getTransform().p;` (both the same code as now), `Point3F offset; offset = point - ...` (308
-// bytes), `Point3F offset = point; offset -= ...` (45), `view->getId() == ownerId` (76: the compare's operand order, worth
-// taking with the real fix), nested ifs for the detail test (+0), the psc local folded into view's initialiser (59, ebp
-// opened), `if( !view ) return true; if( !view->hudAttached ) return true;` (+0); static inlines returning the offset:
-// `( const Point3F &origin, const Point3F &p ) { return p - origin; }` (70), the arguments the other way round (64), with
-// the three subtractions in a Point3F constructor (70), `( Vehicle *v, const Point3F &p )` (69, 284 bytes), an out-pointer
-// form (51).  Untested: Vehicle / SimMovement members that return the position by value.
-// OPEN (pass 5, fable): unchanged, 75/98.  Reading of the three allocations seen (ours: point edi, ownerId slot; with one more
-// ownerId mention: point edi, ownerId ebp; the original: ownerId edi, point slot, ebp unopened): ebp is opened only for a
-// candidate above some weight, so the original has ownerId at two mentions and point at ONE (below the weight that opens ebp).
-// `Point3F offset = point - viewPos;` does not give that: operator-'s `this` is substituted, point still counts three (with
-// `(void) ownerId;`: 79, 284 bytes, the same as the probe alone; with `point - view->getTransform().p`: the same).  A static
-// inline `ssIsObject( view, ownerId )` for the id test: 85 layout, 288 bytes (296 with the probe).  So what is missing is a form
-// that mentions point once and reads it back from its home slot per component, and a second code-free mention of ownerId.
-// OPEN (pass 6, fable): unchanged, 75/98.  `ssm live`: EBX view, ESI detail, EDI point from entry to the offset statement,
-// ownerId nowhere (slot); no @temp takes part, so the only question is which parameter gets EDI.  Measured with bare mentions
-// in the three return arms (71 combinations, none matches): `ownerId;` in the `return true` arm or in the id test's arm gives
-// ownerId EBP (284 bytes, 79/98, point still EDI), also with both (three mentions against point's three: point keeps EDI, so
-// EDI is not decided by the count); `ownerId;` in the dot test's arm (after its last real use, two calls later) gives nothing,
-// and together with the early one puts ownerId BACK in its slot (280 bytes, the code as now): a mention that stretches the
-// life across more calls costs more than it weighs, i.e. the rank is not the mention count alone (uses minus calls crossed
-// fits all five outcomes: ownerId 1-1, 2-1, 3-3, 2-3; point 3-2).  `point;` in any arm changes nothing.  By that reading the
-// original's point is worth <= 0 (three reads, a life across three calls, or one counted read) and ownerId > 0; no form found
-// that gives either.  `view->getId() == ownerId` is still +1 exact (76) and not applied.  Untested: the offset built before
-// the getForwardVector call in another shape, a pointer parameter, a member returning the position by value.
-// OPEN (pass 7, opus): not changed; analysis only.  `ssm live --against` cannot line this one up ("the listing has 88
-// instructions and the object 97").  By the 2.0 scores both parameters cross a call, so neither keeps its arrival register
-// and each scores uses - 2: point 4 - 2 = 2, ownerId 2 - 2 = 0 (no candidate: the slot, as ours).  The original (ownerId
-// EDI, point in its home slot, EBP closed) needs ownerId >= 1 and point <= 0, i.e. ownerId mentioned three times and point
-// twice (one read in the body).  That also fits pass 6's measurements (one more ownerId: EBP for it, point still first).
-// OPEN (pass 8, fable): unchanged, 75/98.  Pass 7's reading is confirmed by a locator: `const Point3F &p = point;` just before
-// the offset (p.x - viewPos.x, ..) together with `if( ownerId != 0 && ownerId == view->getId() && .. )` gives ownerId EDI, point
-// in [esp], EBP shut, 284 bytes, 91 by layout, and `mov eax,[ebx+0x3c]; cmp edi,eax` exactly (so the test is `ownerId ==
-// view->getId()`; do not take the reversed compare).  What is then left: the alias sits in EDX (one `mov edx,[esp]`) where the
-// original loads [esp] afresh for each component (edx, ecx, edx), and the copy to `offset` goes ecx, eax, edx where the
-// original's goes eax, ecx, eax: in the original EDX is not free during the first two copies, i.e. something loaded with the
-// third component is alive to the end of the statement.  Tried on top of the locator (none closer): the alias declared at the
-// function's top (propagated away: the code as now); three single-use aliases (EDI for point again); static inlines `( const
-// Point3F &a, const Point3F &b ) { return Point3F( a.x - b.x, .. ); }` with the arguments either way round, `{ return a - b; }`,
-// `( Vehicle *v, const Point3F &a )`, a float inline `ssSub( point.x, viewPos.x )` per component, `point - view->getTransform().p`;
-// the body, or the body after `view`, as an inline called from the function (not expanded: returns in the middle).  Inert,
-// alone and in every combination with each other (47 variants): `if( !view ) return true; if( !view->hudAttached ) return
-// true;`, the id test as nested ifs, `point - viewPos` for the constructor form, `m_dot( forward, offset )` and `m_dot(
-// offset, offset )` for the two m_asm_dot3 calls.  Bare `ownerId;` one to seven times: always EBP for the fourth candidate, so
-// point must lose its mentions, not ownerId gain more; a late `point;` (before `range`) only strengthens point.  Open
-// question: a natural second code-free mention of ownerId, and what reads `point` three times while counting once.
-// OPEN (pass 10, opus): unchanged.  `alloc --scratch`: request #7, getId's `[ebx+0x3c]` EDX against the original's EAX,
-// "not explained by the round": it follows from ownerId being a register candidate in the original (pass 8's locator gives
-// `mov eax,[ebx+0x3c]; cmp edi,eax`), not from a temporary.  readlocal/chainsplit/predlocal/asgncond/callargs --climb: nothing.
-// OPEN (pass 11, opus): 75/98 (86).  Sweep i's chain nets out to a dead `return false;` after the last return: 80/86 at the
-// original's 284 bytes (a code-free statement: a locator, not kept).  Tried singly: the dot test as `if( !( dot < 0.0f ) ) {
-// range; return ..; } return false;` (74/83; `>= 0.0f` the same), the body under `if( view && view->hudAttached ) { .. }
-// return true;` (76/82), that with the dead return (71/82).  Left: as pass 8.
-// OPEN (pass 12, opus): not an aggregate parameter.  Control (a locator, caller cast to match): `struct SsPointArg { const
-// Point3F *p; };` by value (a 4-byte struct parameter: homed at entry) with `point.p->x` .. per component: 77/98 (91 layout),
-// 280 bytes: the member is loaded once and kept in a register, not reloaded per component as the original does.  The callers
-// (ssBeam.cpp, Projectile) pass a Point3F lvalue, so the parameter is a pointer or reference in any case.
-// OPEN (colouring, 2026-12-02): reference/BCC32-ALLOCATOR.md "The colouring": ours gives point EDI; ownerId has no
-// register by demand, not priority: it is live across a statement needing 3 scratch registers (constraint 0x1dc7) and
-// when its turn comes only EDX, ECX, EBP are free (three, not more than three).  The original sees four free there.
-// OPEN (pass 13, opus): colour.py (model right in all 14): after the top three (view EBX, detail ESI, viewPos EAX) the order
-// is by demand, and point and ownerId both carry demand 3 (con 1dc7), so point goes first (index 3 against 10) and takes EDI
-// from four free (EDX ECX EDI EBP); ownerId then sees three.  Every statement in ownerId's range is in point's, so ownerId can
-// never carry more demand: the original needs either ownerId ranked above point (weight: ownerId 1, point 3) or point to see
-// only three free at its turn (one more conflict with a top-three entry, or a fourth top entry holding EDX/ECX/EDI) so that
-// point is refused and ownerId then gets EDI from four.  Not compiled this pass.
-// OPEN (pass 14, opus): 75/98 (86).  Proved with `alloc --rewrite`: `c2@3` (ownerId just above point), `c1@10` and `c1@13`
-// (point just below ownerId, or last) all MATCH; `c1@4/6/9` (point still above ownerId) and `c2@0/2/4` do not.  So the one
-// fact is ownerId ranked above point (ours: point 3, ownerId 1; point is c1, so a tie goes to point).  Tried: the work after
-// the owner test under `if( ownerId != view->getId() || detail >= 0.75f ) { .. } return false;` (point halved: 74/82), that
-// with `!( .. && .. )` (the same), and with the dot test as `if( dot >= 0.0f ) { .. }` (73/79, 276 bytes); the owner test as
-// nested ifs (75), `SimObjectId viewId = view->getId();` (76/87, a new local: not kept), the operands of && swapped (75/85).
-// OPEN (pass 15, fable): 75/98 (86), unchanged; `Point3F offset = point - viewPos;` for the constructor form (the same object).
-// PROVED, the exact window: `alloc --rewrite 'c2@3'` MATCH, `'c2@2'` (ownerId third, viewPos fourth) 80/98, `'c2@1'` 74/98; and
-// by weight (a diagnostic grid of bare mentions, `ssm try --alt`): ownerId at 3.5 (the test + two at the top + one in the
-// `return true` arm) MATCH 98/98; at 2, 2.5 and 3: 79/98 (ownerId EBP, point EDI: a tie at 3 goes to point, made first); at 4 and
-// more: 74 (ownerId, made before detail and viewPos, wins their tie at 4 and enters the first three).  So the original's EDI
-// entry weighs strictly more than 3 and less than 4, or exactly 4 and is MADE AFTER viewPos: an unnamed optimizer temporary
... (133 more lines: git diff -W 0c0710d9f 20cfce6ae -- src/game/code/ssShippedProjectile.cpp)
```

## 3. `SimGui::SPMainDelegate::onNewContentControl` 0x005428dc (src/game/code/ssSPMainDelegate.cpp, 1427 bytes, was DIFF)

2026-12-09 11:32, merge 20cfce6ae.
- The last five functions by the maintainer's ruling: the linked file is identical

```diff
@@ -426,233 +426,163 @@ void SPMainDelegate::reloadVehicleDefIfChanged()
 // A different planet than the one the campaign last loaded: the squad's records are marked on the new planet's quota record, and the
 // inventory of every vehicle the squad flies (the chassis, its components and its weapons, counted from the stored vehicle files)
 // is raised into the campaign's stash record, and into the planet's chassis quota for the vehicles beyond what the stash held.
 //@WRITTEN 0x005426f0 SimGui::SPMainDelegate::loadVehicleDefWithInventory
 void SPMainDelegate::loadVehicleDefWithInventory( const char *oldPlanet, const char *newPlanet )
 {
    oldPlanet;
    SaveGame::Inventory *planet = gCampaignRoster.campaign->findPlanetByName( newPlanet );
    SaveGame::Inventory *stash = &gCampaignRoster.stashVehicleQuota;
    SaveGame::Inventory counted;
    ssClearVehicleQuotaRecord( &counted );
 
    for( Int32 slot = 0; slot < SS_CAMPAIGN_SQUAD_SLOT_COUNT; slot++ )
    {
       if( slot == SS_CAMPAIGN_PLAYER_SLOT )
          continue;
       else if( gCampaignRoster.pilots[ slot ] )
       {
          Int32 id = gCampaignRoster.findRecordIdByName( gCampaignRoster.pilots[ slot ]->name );
          planet->m_quotaFlags[ id ] = 1;
       }
    }
 
    for( Int32 slot = 0; slot < SS_CAMPAIGN_SQUAD_SLOT_COUNT; slot++ )
    {
       SSCampaignVehicleSnapshot &snapshot = gCampaignRoster.vehicles[ slot ];
       if( snapshot.length <= 0 || !snapshot.data )
          continue;
       Vehicle *vehicle = static_cast<Vehicle *>( loadPersistentFromMemory( snapshot.length, snapshot.data ) );
       counted.m_chassisQuota[ vehicle->definitionId ]++;
       VehicleDefinition *definition = ssVehicleDefShippedRecord( vehicle->definitionId );
       Int32 mountCount = definition->mountPointDefinitions.size();
       for( Int32 mount = 0; mount < mountCount; mount++ )
       {
          SSComponent *component = findRegistryEntryByKey( vehicle->mountState.mountCodes[ mount ] );
          if( component )
             counted.m_componentQuota[ component->key ]++;
       }
       SSMountTypeList weapons = vehicle->weaponArray->typeList;
       for( Int32 i = 0; i < weapons.bytes[ 0 ]; i++ )
       {
          int type = weapons.bytes[ 1 + i ];
          if( type )
             counted.m_weaponQuota[ type ]++;
       }
       delete vehicle;
    }
 
    for( Int32 i = 0; i < 0x400; i++ )
       if( counted.m_componentQuota[ i ] > stash->m_componentQuota[ i ] )
          stash->m_componentQuota[ i ] = counted.m_componentQuota[ i ];
    Int32 have;
    for( Int32 i = 0; i < 0x100; i++ )
       if( ( have = counted.m_weaponQuota[ i ] ) > stash->m_weaponQuota[ i ] )
          stash->m_weaponQuota[ i ] = have;
    for( Int32 i = 0; i < 0x40; i++ )
    {
       counted.m_chassisQuota[ i ] -= stash->m_chassisQuota[ i ];
       if( planet->m_chassisQuota[ i ] < counted.m_chassisQuota[ i ] )
          planet->m_chassisQuota[ i ] = counted.m_chassisQuota[ i ];
    }
 }
 
 // The screen's controls are filled in when its content arrives.  The scramble screen only picks the picture, palette and button frames
 // of the player's race.  SPMain builds the help control over the text format, shows the statistics panel (and the START button after
 // the first visit), sets the mission's one-line description, focuses the squad logo and presses it, then fills the portrait, squad
 // logo and name, pilot name and rank and the campaign's tech level.
-// OPEN: 441/445 layout. `GuiSPHelpCtrl *help = new GuiSPHelpCtrl;` the original keeps the new result in edi, ours spills it to [esp+S]; `help` declared first/assigned later, new X(), --probe: nothing. (The `/ 2` is now `>> 1` as the original has no jns/adc.)
-// The original's frame is 4 bigger with [esp+4] and [esp+8] never referenced (human sits at +0xc): two dead scalar slots before
-// `human`.  Also tried: `format` assigned apart, `!= NULL`, `effects` in the if or assigned apart; --probe again after the
-// description became the GuiTextWrap the original casts to: no hit.  Outer `GuiTextFormat *format; GuiSPHelpCtrl *help;` at the
-// top (the inner format shadowing) gives one dead slot and 394 exact, but the new temporary still spills: not kept.
-// OPEN (pass 2, opus): a register-cap case (55+ entries).  `ssm alloc --solve`: "human must not be a register candidate" gives every
-// instruction (427 exact, distance 0; the frame aside); "rank" or "portrait" not a candidate: 419 / 397.  One fewer candidate
-// fixes `help`: reusing `squadName` for the rank control gives 404 / 443 (only squadName's own cast then sits in ESI where the
-// original uses the cast's EAX directly), `rank` reused for techLevel 416 / 437 (techLevel ESI for EBX); a dead `BitmapCtrl
-// *picture;` at the top 394 / 441 (a stand-in).  Not found: what makes `human` (sete into [esp+0xc]) no candidate.
-// OPEN (pass 3, opus): 384/445 (441).  `--frame`: the original has two 4-byte homes between oldGui and human (ours human at
-// [esp+0x4], the original at [esp+0xc]) and no home for the `new GuiSPHelpCtrl` temporary (ours #31 of 54, below the cut).
-// The solve: only `human` or `@temp29` out of the table gives every instruction (427, distance 0); taking out any other
-// entry gives another object.  Tried singly: `strcmp( .. ) == 0`, `UInt8 human`, the cybrid string named first (364/430),
-// `Int32 tag = newGui->getTag();` (390/436), `if( ( effects = resolveEffectSubsystem( manager ) ) != 0 )` (362/441),
-// portrait/squadLogo renamed to the scramble arm's picture/button (same object: separate scopes).  Left: the two dead
-// homes before human, which would also explain human's place.
-// OPEN (pass 4, opus): 384/445 (441), unchanged; frame 152 against 156.  The original never touches [esp+0x4] or
-// [esp+0x8] (the only `[esp+0x4]`/`[esp+0x8]` operands are the pushed Point2I arguments), so the 8 bytes before human
-// are dead homes: cut entries declared before human whose stores the optimizer dropped (`effects` is the only local there).
-// Tried with --with: human from a static inline `isRace( const char *race, Int32 tag )` (367/434) and from `isRace( Int32
-// tag )` with a named `race` local (364/430): both worse.
-// OPEN (pass 5, opus): two things, both needed: the 8 dead bytes AND human in memory.  Locators in the scramble block before
-// human: `Point2I dead; (void) &dead; bool human; (void) &human; human = ..` MATCH (so do two address-taken dead Int32s);
-// a dead `Point2I dead;` alone (it gets a home by the type rule, nothing touches it) 392/441, the same object as the two dead
-// Int32s; `Point2I dead;` + `struct { bool v; } human;` 427/445 (layout complete, frame 4 too big, human at [esp+0x10]);
-// `struct { Int32 a, b; bool human; } r;` 431/445 (layout complete, homed in pass 2: other offsets); `struct { bool v; }
-// human;` alone 414 (1451 bytes).  No real class fits a race flag (no BitSet8).  Left: the natural 8-byte dead local (an
-// unused Point2I?) and what takes human's address.
-// OPEN (pass 6, opus): the cut: 54 entries; human c4 (1.645, #22) is a candidate with no register, the `new GuiSPHelpCtrl`
-// <temp> c14 is #31 (0.762), just below the cut.  By the 127-entry rule two locals declared and never used get weight-0
-// entries below the cut and are homed with no code: two dead `Int32` (or a `BitmapCtrl *` and a `GuiButton *`) declared
-// just before human give the original's frame (392/441, +8 exact, the same object either way; at the function's top the
-// same).  Not kept: no sibling delegate or Tribes counterpart shows what they were (the maintainer's rule).  Left with them: human
-// a candidate (the original homes it: one entry more above c14 or human out) and the help temporary.
-// OPEN (pass 7, opus): 384/445 (441).  PROVEN with the two dead `Int32` before human as a locator (392/441): `alloc --rewrite
-// '-human,c16@30'` MATCH (human below the cut, the `new GuiSPHelpCtrl` <temp> in at #30); `c16@30` .. `c16@10` alone 436-442.
-// So the original has two 4-byte records with no code before human AND human no candidate (weight under the help temporary's
-// 0.76, or address-taken: ours weighs it 1.64, def + four ternaries under `if( m_scramble )`).  Tried: `if(
-// isScrambleScreen() )` (the class's inline: the same object, no records).  Left: what the two records and human's lower
-// weight are (an inline expanded before the race test whose parameters are dropped would give both if it also nests the uses).
-// OPEN (pass 8, opus): 384/445 (441).  In weights: human (c4) = def 0.50 + palette ?: 0.50 + picture ?: 0.13 + two button ?:
-// 0.25 = 1.64; it must fall under the help temporary (c14, 0.76, tie group of five at the cut, c14 made after c13 `help`),
-// i.e. about half its weight, while the help temporary goes in.  The two 4-byte homes are weight-0 records made between
-// oldGui (c1) and human (c4) in the list: declared after the parameters and before human.  No twin shows them: the other
-// onNewContentControl of this tree (TheTeam, Recruit, VehDepot, Debrief, Profile) and Tribes' (PlayerSetup, Options) declare
-// no unused locals, onDialogPush (MATCH) has `bool human` alone.  Tried: `else if` after the scramble arm's return (381),
-// `bool human; human = ..;`, `strcmp( .. ) == 0` (same object), two dead Int32 at the arm's top (392, the known locator).
-// OPEN (coordinator, 2026-12-08): 427/445, all 445 instructions paired, 1427 B = the original's, after one `GuiButton *button;` at
-// the top for both lookups (`alloc --cut`: one entry fewer; button and squadLogo were both EAX).  Left: the frame, 148 against
-// 156 bytes: the original has 8 bytes no instruction touches between `oldGui` and `human`.  DIAGNOSTIC, each MATCH, none
-// committed (the owner rules on unused declarations): `Point2I extent;` after `button`, or before it, or `Control *a, *b;`,
... (119 more lines: git diff -W 0c0710d9f 20cfce6ae -- src/game/code/ssSPMainDelegate.cpp)
```

## 4. `SimGui::MapViewDelegate::onNewContentControl` 0x00549bf0 (src/game/code/ssMapViewDelegate.cpp, 115 bytes, was DIFF)

2026-12-09 11:32, merge 20cfce6ae.
- The last five functions by the maintainer's ruling: the linked file is identical

```diff
@@ -90,61 +90,23 @@ void MapViewDelegate::onGainDelegation()
 //@WRITTEN 0x00549be0 SimGui::MapViewDelegate::onLoseDelegation
 void MapViewDelegate::onLoseDelegation()
 {
    m_helpControl = 0;
    m_canvas->setHelpCtrl( 0 );
 }
 
-// OPEN (pass 4, opus): `ssm alloc --solve`: MATCH with newContent no register candidate; locator only.  No natural construct
-// gives a never-read pointer parameter a home: empty inlines taking it by value, `T *&` or `T * const &`, `Base::f( o, n )` to an
-// empty inline, a template `unused( const X & )`, `n = 0;` all leave it weight 0 in ECX, unstored (reference/BCC32-ALLOCATOR.md).
-// OPEN (pass 3, opus): --flow: control flow and computation the same, only kuna's dead ECX argument to evaluate (the spill of newContent); the studio's unused-parameter idiom at the top (`oldContent; newContent;` either order) gives 40-41 of 43, `oldContent;` alone 38; only `oldContent;` first with `newContent;` last matches (below).
-// OPEN (pass 2, opus): 38 of 43 (40 layout).  Locator: bare `oldContent;` as the first statement and `newContent;` as the last gives MATCH (115 bytes; either alone, or both at the end, does not: oldContent takes EDI); not committed: no natural use found that weighs the same.
-// OPEN: 37 of 43; the original spills its third register argument (newContent, ecx) to a 4-byte frame slot that nothing reads (push ecx / mov [esp],ecx ... pop edx) and the string at 0x6fae77 sits elsewhere in the pool; tried: --probe ( (void) palette; does not help), no natural use of newContent found.
-// OPEN (pass 5, opus): not a class type: newContent's type is fixed by Delegate::onNewContentControl( Control *, Control * ),
-// and Tribes' overrides take `Control *newGui` too.  Control (a locator): `struct { Control *c; } keep; keep.c = newContent;`
-// at the top 42/43, `= { newContent }` 40/43; `(void) &newContent;` stays the only MATCH.
-// OPEN (pass 6, opus): colouring: the slot is newContent's home after an eviction, so the original has newContent live
-// to the end (mentioned last) and oldContent mentioned first; the base Delegate::onNewContentControl is out of line
-// (simGuiDelegate.cpp), so no Parent:: inline explains it, and the studio's bare `newContent;` is ruled out here.
-// OPEN (pass 7, opus): proven (`alloc --ranges` of the bare `oldContent;` first / `newContent;` last, MATCH 43/43): newContent
-// weight 1, live 112-120, demand 3 (0x1dc7); free when it is coloured: ECX (refused), EDI, EBP, as oldContent (live at 112)
-// holds EDX: 3 <= 3, no register, homed.  An inline taking it and ignoring it counts nothing (`static inline void f( Control * )
-// {}` 38/43); one whose body is `c;` counts (newContent EDI, 38/43); `if( x ) {}` 41/43 +3 instructions.  Owner to rule.
-// OPEN (pass 8, fable): 38/43 (40), unchanged.  ssm try, exact text and score: `oldContent;` first with `newContent;` last
-// MATCH 43/43 (115 B); with `newContent;` BEFORE the last statement (`newContent; manager->deleteObject( palette );`) MATCH
-// too, so its life need only pass applyPalette; with a never-read `Control *content = newContent;` last MATCH; `newContent;`
-// last alone, or `oldContent, newContent;` last, 38/40 (114 B); `oldContent;` first and `newContent;` before the `new` 38/40;
-// `newContent == 0;` last 43/43 instructions but 126 B; a named `Int32 index = palette->m_paletteIndex;` with `newContent;`
-// last 37/39.  An inline with an empty body and a NAMED parameter is no mention (measured on registerOrReplaceEntry this
-// pass), Delegate::onNewContentControl is out of line (0x005cbed8), and no Tribes delegate mentions its parameters after
-// the first line (`curGui = newGui;`): no committable form found.
-// OPEN (pass 9, fable): 38/43 (40), unchanged.  New diagnostics (ssm try, exact text): an inline getter whose result is
-// dropped is a mention with no code: `oldContent->getCanvas();` first with `newContent->getCanvas();` last MATCH 43/43
-// (115 B), also with `Canvas *root = newContent->getCanvas();` last, and mixed with the bare mentions; `newContent->getTag();`
-// last 43/43 instructions but 123 B.  The first parameter UNNAMED (`( Control *, Control *newContent )`, Tribes' spelling)
-// is no mention: the same object as now, with `newContent;` last 38/40 (114 B).  The twin decides between count and
-// address: InputConfigDelegate::onNewContentControl (0x0054c7fc, it also opens with clientCursorOn and homes newGui)
-// matches only with newGui's ADDRESS taken (`Control **keep = &newGui;`, committed there, or `Control *&keep = newGui;`);
-// `oldGui;` first with `newGui;` last, and the getter pair, are 16/19 there (51 B against 52).  An address matches here
-// too (pass 5), so the one source that explains both is a reference bound to newGui or its address, not a count; both
-// classes derive from Delegate directly and share no inline: no natural form found.
-// OPEN (round h, fable, 2026-12-09): 38/43 (40), unchanged.  ssm try, each MATCH 43/43 (115 B) here and on the twin (all
-// diagnostics): `(SimObject *&) newContent;`; `f( &newContent );` with `static inline void f( Control **gui ) { gui; }`;
-// `f( newContent );` with `( Control *const &gui ) { gui; }`, or with `const Control *f( const Control *const &gui ) { return
-// gui; }` and the result dropped.  The same object as now: those inlines with an empty body, a by-value parameter mentioned,
-// `destroy( &newContent );` (talgorithm.h's template), `Control *content = f( newContent );`.  So the address is taken by a
-// reference (or `&newContent`) handed to an expanded inline that names its parameter and drops it; the list of what was
-// tried is above InputConfigDelegate::onNewContentControl (ssInputConfigDelegate.cpp).  Which inline is not found.
+// The original takes newContent's address and drops it (the parameter homed at entry, never read): the same case
+// as InputConfigDelegate::onNewContentControl, where the comment says what is known (maintainer's ruling, 2026-12-09).
 //@WRITTEN 0x00549bf0 SimGui::MapViewDelegate::onNewContentControl
 void MapViewDelegate::onNewContentControl( Control *oldContent, Control *newContent )
 {
+   &newContent;             // see above: the address taken, nothing else
    Console->evaluate( "clientCursorOn();", true, 0, 0 );
    m_previousContentExtent.set( 0, 0 );
    loadHudButtonBitmaps();
    HudPalModCtrl *palette = new HudPalModCtrl;
    manager->addObject( palette );
    palette->applyPalette( palette->m_paletteIndex );
    manager->deleteObject( palette );
 }
 
 //@WRITTEN 0x00549c64 SimGui::MapViewDelegate::onKeyRepeat
```

## 5. `SimGui::InputConfigDelegate::onNewContentControl` 0x0054c7fc (src/game/code/ssInputConfigDelegate.cpp, 52 bytes, was DIFF)

2026-12-09 11:32, merge 20cfce6ae.
- The last five functions by the maintainer's ruling: the linked file is identical

```diff
@@ -991,44 +991,24 @@ void InputConfigDelegate::buildInputConflictMessage( SimInputEvent *input )
 //@WRITTEN 0x0054c7c0 SimGui::InputConfigDelegate::onAdd
 bool InputConfigDelegate::onAdd()
 {
    if( !Parent::onAdd() )
       return false;
    m_canvas = static_cast<Canvas *>( manager->findObject( "simCanvas" ) );
    return true;
 }
 
-// OPEN (coordinator, 2026-12-09): 16/19, 47 B against 52.  A never-read `Control **keep = &newGui;` as the first statement stood
-// here and gave MATCH: a stand-in (a dead local), removed under the maintainer's rule.  The original stores newGui (ECX) to a home
-// nothing reads (`push ecx; mov [esp],ecx`), as MapViewDelegate::onNewContentControl (0x00549bf0) does: there a bare `oldContent;`
-// first with `newContent;` last also matches (a count); here only the address does (`oldGui;` first with `newGui;` last, and
-// `oldGui->getCanvas();` .. `newGui->getCanvas();`, are 16/19).  One source for both is not found: both derive from Delegate
-// directly and share no inline; Tribes' delegates open with `curGui = newGui;`.
-// OPEN (round h, fable, 2026-12-09): 16/19, unchanged.  `alloc --ranges` of the counted form: newGui demand 3, six registers
-// available, `this` EBX and oldGui EDX held: five free, so no count homes it (it would need four holders in EAX..EBX).  What
-// takes the address is narrower than "a reference local" (ssm try, each MATCH here AND on MapViewDelegate, all diagnostics):
-// a REFERENCE that is evaluated and dropped: `(SimObject *&) newGui;` (`(DWORD &)`, `(float &)`); an expanded inline whose
-// reference or pointer-to-pointer parameter is MENTIONED and dropped in its body: `static inline void f( Control *const &gui )
-// { gui; }` with `f( newGui );`, `( Control **gui ) { gui; }` or `{ *gui; }` with `f( &newGui );`, `const Control *f( const
-// Control *const &gui ) { return gui; }` with the result dropped.  No address (the same object as now): the same inlines with
-// an empty body or an unnamed parameter, `{ gui->getCanvas(); }`, `{ const Control *c = gui; }`, `Control *c = f( newGui );`,
-// a by-value parameter mentioned, `( SimObject *const &obj ) { obj; }` (a base conversion: a temporary), the template
-// `destroy( &newGui );` (talgorithm.h), `sizeof( &newGui )`, `static_cast<SimObject *>( newGui );`, `newGui = newGui;`,
-// `oldGui = newGui;`, `1 ? (void) 0 : (void) Console->printf( "%p", &newGui );` (folded before the tree is built), a local
-// struct's static member taking `Control *&`.  With code the original lacks: `min( oldGui, newGui );` (homes oldGui, a
-// compare), `Parent::onNewContentControl( oldGui, newGui );` (a call), `if( false ) f( newGui );` and code after a `return;`
-// (bcc32 keeps both), `struct { Control *c; } keep; keep.c = newGui;` (18/19: its store comes AFTER `mov ebx,eax`, so the
-// original's store is the parameter's own home), a `bool` local for the echo argument.  So the original passes newGui to an
-// expanded inline taking a reference (or `&newGui` to one taking a pointer) whose body names that parameter and does nothing
-// with it: an inline with the studio's bare `x;` for an unused reference parameter, or one returning it whose result the
-// caller drops.  Which inline is not found: none of darkstar's or Tribes' takes a `Control *const &` or `Control **`.
-// The 1.004 build's copies (0x0054ed30 here, 0x0054c124 MapViewDelegate's) are the same code, the store included.
+// The original takes newGui's address and drops it: the parameter is homed at entry (`push ecx; mov [esp],ecx`)
+// and never read.  bcc32 marks a parameter so only for an address or reference that is evaluated and dropped
+// (reference/BCC32-ALLOCATOR.md, "Every address node"); which statement the studio had is not known, so it is written as the plain one
+// (maintainer's ruling, 2026-12-09).  MapViewDelegate::onNewContentControl is the same case.
 //@WRITTEN 0x0054c7fc SimGui::InputConfigDelegate::onNewContentControl
 void InputConfigDelegate::onNewContentControl( Control *oldGui, Control *newGui )
 {
+   &newGui;                 // see above: the address taken, nothing else
    Console->evaluate( "clientCursorOn();", false, 0, 0 );
    populateInputConfigList();
    applyListSelectionToScriptField();
    refreshInputConfigButtons();
 }
 
 //@WRITTEN 0x0054c830 SimGui::InputConfigDelegate::onDialogPush
```

## 6. `Vehicle::buildDamageRegionNodeTables` 0x00469ee4 (src/game/code/ssVehicleModule.cpp, 1236 bytes, was DIFF)

2026-12-09 03:37, merge 8abacba77.
- Vehicle::buildDamageRegionNodeTables matches: if/else break in the region loop, next initialised in the link loop

```diff
@@ -1490,257 +1490,163 @@ void Vehicle::setReactorLatch( bool on )
 //@WRITTEN 0x00469e90 Vehicle::findRegionNode
 TS::ShapeInstance::NodeInstance *Vehicle::findRegionNode(
    Int32 regionKey, Int32 index )
 {
    // The table is read twice through the definition (0x00469e98 for the test, again for the
    // slot): no table local.  The index parameter itself is replaced when negative.
    if( !vehicleDefinition->regionNodeIndices )
       return 0;                                                    // 0x00469ea2
    Vector<int> *regionNodes =
       ( *vehicleDefinition->regionNodeIndices )[ regionKey - firstDamageRegion ];   // 0x00469ea9..0x00469ebb
    if( index < 0 )
       index = regionNodes->size() - 1;                            // 0x00469ebf..0x00469ec1
 
    const Int32 id = ( *regionNodes )[ index ];                     // 0x00469ec2..0x00469ec5
    // the shape pointer is read only on the found path (0x00469ece, after the test)
    if( id >= 0 )                                                   // 0x00469eca jl to the tail
       return shapeInstance->getNode( id );                         // 0x00469ece..0x00469ed7
    return 0;                                                       // 0x00469edf
 
 }
 
-// OPEN: 340 of 407 (347 layout), 1208 of 1236 bytes.  One `node` shared by the three node-link loops and a named `id` in the aux
-// loop fixed the edi/esi swap (296 -> 340).  Left: the aux loop keeps ids and its i in frame slots in the original ([ebp-0x44],
-// [ebp-0x4c]) and the first getNode index in [ebp-0x48]; ours keeps ids and i in eax/edx and `id` in the frame, and CSEs the
-// aux vector from the loop test into the body; tried 2026-11-24: id declared first / at the top, the outer i, a separate
-// index for the aux loop (+2 layout, +12 bytes), (void) probe earlier.  Earlier notes follow.
-// The original keeps the loop counter in edi and the node pointer / nodeName in esi in every loop, ours the reverse; the last
-// (aux) loop keeps ids, its first index and i in frame slots where ours uses registers; tried: per-loop `Int32 i` in every
-// combination, `i`/`index`/`nodeName` declaration order (--permute), nodeId local vs inline in push_back, (void) probe.
-// `int nodeId` (Vector<int>::push_back takes const int &; an Int32 needed a converted temporary) took it 316 -> 337 layout; the aux
-// loop's `id` stays Int32 (int there is -5: the shipped code converts).  Ours is still 26 bytes short, mostly in the last (aux link)
-// loop, where the shipped code copies ( *ids )[ i ] to a slot before indexing the node list.
-// OPEN (pass 2, opus): unchanged, 347/407.  The aux link loop's frame in the original, by offset: ids [ebp-0x44], a copy of
-// the first id [ebp-0x48], the inner counter [ebp-0x4c] (declaration order ids, id, counter), with each id value in EDI
-// (`mov edi,[..]; mov [ebp-0x48],edi` for the first, `mov edi,[..]; mov eax,edi` in the loop); ours keeps id in a slot and
-// the counter and ids in EAX/EDX.  The aux build loop stores push_back's element as `mov ecx,[v+0xc]; mov eax,[v]` (array
-// first; ours count first).  Tried: `row->increment(); row->last() = id;` (0), `aux->last()->increment(); ->last() = id` (-44),
-// `int id` in both aux loops (0), the function's `i` as the id with a `j` counter (-24 / -59), no id for the first node and
-// an inner `Int32 id` (0), a `first` local (+2 layout, +8 bytes), no id at all (-1).
-// OPEN (pass 3, opus): --flow: the original reads vehicleDefinition->auxiliaryNodeIndices again in the aux link loop's body (4 x
-// against 3).  The inner `Int32 id = ( *ids )[ i ];` (a second variable, as the frame shows) gives that reload: `same computation`,
-// 339/407 (349 layout, was 347).  Left: ids and the inner counter in EDX/EAX where the original has slots, the inner id in a
-// slot where it has EDI; the push_back operand order.  The sweep's chain (one function-level `int id`, no ids local) is 353/369
-// at 1295 bytes against 1236: not taken.
-// OPEN (pass 4, opus): chain g (`Vector<int> &items = *( *vehicleDefinition->auxiliaryNodeIndices )[ index ];`, the inner
-// loop's bound re-read through the definition: safe, nothing in the loop writes it) is 348/366 at 1267 bytes against 1236
-// (ours 1216): it adds a slot copy round the first id (`mov ecx,[s]; mov [s],ecx`), not the original: not taken.
-// OPEN (pass 5, opus): 339/407 (349), unchanged.  Read from the bytes: the aux link loop's [ebp-0x48] is the first
-// getNode's inline parameter homed (EDI holds the id, the inline's copy sits in the slot), the loop's own getNode takes it
-// in EAX (`mov eax,edi`); its counter is in [ebp-0x4c].  So the original's table drops the first getNode's parameter and
-// the counter (more than 31 candidates: the push_back and resize inlines' temporaries), ours does not.  Tried: one outer
-// `Int32 id` assigned in the loop with a `j` counter (339/347), with the function's `i` (253/285), `j < ids->size()`.
-// OPEN (pass 6, opus): 339/407 (349).  `alloc --scratch` #124: the aux push_back's array/count order (count requested
-// first in ours), "not explained by the round".  `Vector<int> *row = aux->last(); row->push_back( id );` (folded, same),
-// `( *aux )[ aux->size() - 1 ]->push_back( id )` (328/347), `int id` (338/347).  The shapes climb: `Int32 count =
-// damageRegionCount; vitalRegions.setSize( count );` before the memset gives 349/356 (1222 B; with `count` in the memset too
-// 348/355, 1219 B): one more candidate pushes setSize's `this`/parameter below the 31-entry cut, as the original homes them
-// ([ebp-S] stores of &vitalRegions then the count): it locates the cut, it is not the original's local.  Not kept.
-// OPEN (pass 7, opus): 342/407 (363).  The link loop's `aux` local (`SSRegionNodeIndexLists *aux = vehicleDefinition->
-// auxiliaryNodeIndices;` for the bound and the row) 339/349 -> 342/363.  Tried singly on the old body: `Int32 region = index +
-// firstDamageRegion;` in the region loop (328/347), `NodeInstance *next = shapeInstance->getDetail( i );` (343/351), the same
-// for getNode (343/351), `count` (349/356); with aux: + detail + getNode locals 340/364.  `--frame` now: ours homes the inner
-// `id` (evicted, #15 of 43) where the original has no record; `getNode( ( *ids )[ i ] )` direct 340/362, the outer id
-// reassigned 353/361.  Left: the inner loop's id/temporary and the push_back operand order.
-// OPEN (pass 8, opus): 342/407 (363).  `--frame`: ours homes the inner `id` ([ebp-0x4c], evicted #15 of 43) where the
-// original has the line's getNode <temp> there.  Grid (each with `i < ids->size()` too, same code): inner `getNode( ( *ids
-// )[ i ] )` 340/362; outer `getNode( ( *ids )[ 0 ] )` 353/361; both 339/361; outer `getNode( id = ( *ids )[ 0 ] )` 340/361,
-// with the inner direct 352/361.  Left: which candidate the original drops so the getNode parameter keeps EDI.
-// OPEN (pass 9, opus): size 1217 against 1236.  Read from the bytes, the original's aux link loop re-reads
-// `vehicleDefinition->auxiliaryNodeIndices` in the test and the row (no `aux` local), homes `ids` [ebp-0x44], the first
-// getNode's parameter [ebp-0x48] and the inner counter [ebp-0x4c], and holds the id in EDI: three homes ours lacks.
-// Tried: no aux local (339/349, 1216 B), the inner `id` as the outer one reassigned (353/361), both (339/347, 1208 B).
-// OPEN (pass 10, opus): not the cut.  43 entries; `ids` (c17, 40.0, #11) and the link loop's counter (c20, 52.0, #7) are far
-// above the 31st, so the original's homes for them are eviction or no entry, not rank.  Table rewrites: both out 358/407
-// (dist 131 from 174), with the inner id out too 296, the getNode <temp> c19 in as well 296: no table gives the original.
-// OPEN (pass 11, opus): 342/407 (363).  `--flow` agrees with pass 9's reading: the original reads `vehicleDefinition->
-// auxiliaryNodeIndices` 4 times (ours 3: the `aux` local), so the link loop re-reads it in the test and the row; the
-// bytes there: index [ebp-0xc], ids [ebp-0x44], the outer id EDI stored to the first getNode's parameter home [ebp-0x48],
-// the inner counter [ebp-0x4c], the inner id EDI copied to EAX for getNode, node ESI.  Tried (grid): no aux local alone
-// 339/349, with `node = getNode( ( *ids )[ 0 ] )` 338/347, with the inner id direct 335/346, with `id` reassigned 339/347,
-// and the last with `Int32 j; j < ids->size()` 339/347; with the aux local kept: outer direct 353/361, id reassigned 353/361.
-// OPEN (pass 12, opus): 356/407 (366), 1219 bytes against 1236 (was 342/363, 1217): one function-level `Int32 id` for the
-// aux build loop and both link-loop reads (the original's EDI in both: the build loop's id refuses EAX..ECX).  `alloc
-// --cut` on it: nothing (the cut no longer binds); `--solve --solve-budget 60`: not solved by priorities, best "i must
-// rank below ids: 12.00 too heavy" (dist 212 -> 154).  The original's link loop homes ids, the outer getNode parameter and
-// the inner counter and gives the inner getNode parameter EAX (ours: inner counter EAX, that parameter homed): the inner
-// statement's demand (3 scratch in the original's code) is the lead.  Tried on this body: no `aux` local (345/355),
-// `getNode( ( *ids )[ 0 ] )` (352/364), the inner direct (345/366), `getNode( id = .. )` inner (same code); climb within
-// the loop: `ids` re-read as `( *aux )[ index ]` at its first use 1236 B but 349/370 (a locator, +5).
-// OPEN (pass 13, fable): 356/407 (366), unchanged.  PROVED (1): `alloc --rewrite 'c12@1'` (the aux build loop's push_back
-// `this` temporary, 96.01, ranked above `node`, 97) removes the push_back hunk (`mov ecx,[esi+0xc]; mov eax,[esi]`, array
-// first): that temporary is one of the first two entries in the original, so `node` weighs under 96.01 there (or the
-// temporary more).  PROVED (2): on the body WITHOUT the link loop's `aux` local (the original re-reads the definition in the
-// test and the row), `alloc --variants F --pick noaux --rewrite '-c17,-c19,-c18,pad@28,pad@28,pad@28,c12@1'` (ids, the
-// inner counter and the first getNode parameter out of the table, three pads to hold the cut) gives the original's link
-// loop instruction for instruction (361/369, 1220 B) but for ONE thing: ours carries the test's `vehicleDefinition->
-// auxiliaryNodeIndices` load into the row as a common subexpression (@temp29, EDX: `mov edx,[edx+0xc]`), the original
-// loads the definition again at the body's top.  So the original has ids, the counter and the first parameter in the
-// table but without a register (each of -c17/-c19/-c18 alone or in pairs is worse: ids takes EAX when only the other
-// two go), and nothing carried from the test into the body.  What does NOT do it (each scored): `Vector<int> &ids`
-// (same object as the pointer), while loops for either or both (same object), `getNode( id = ( *ids )[ 0 ] )` and the
-// inner one likewise (352-366), the id read direct in either call (345-366), a `link` node of the loop's own and/or a
-// block `Int32 id`, inner or outer (265-363), the function's `i` as the id with a `j` counter (243/288), `(void) &ids;
-// (void) &j;` locators (noaux 345/362; with aux 364/376 at 1225 B), an empty inline called in both bodies (same object),
-// `if( 0 ) findRegionNode( 0, 0 );` in both bodies (bcc32 KEEPS the dead call behind a jmp: the counter and ids are then
-// homed as shipped, 0x1c00, but the code is there: not it), `--shapes forwhile,forwhileunsafe,forscope,splitcounter
-// --climb --beam 3 --within` the loop (12 variants, none rise); `ids->address()[ i ]`, `*( ids->begin() + i )`,
-// `ids->first()`, `i < ids->size()`, `int i`, the row through `address()[ index ]` (all the same two objects).  The lead:
-// a form in which the three refuse EAX..ECX (a call's constraint, or a statement of demand 3 that the inner getNode
-// parameter is not in).  The reload at the body's top need not be a missing common subexpression: a CSE temporary that
-// gets no register is recomputed at its use, never homed (compareServerListEntries' @temp24, this round), so @temp29
-// without a register gives exactly the original's two loads: FOUR values of the link loop (ids, the counter, the first
-// parameter, @temp29) lose their registers there and the inner parameter (EAX) and the id (EDI) keep theirs.
 // The definition owns two separate vectors. Their rows are built once; the node links and the
 // vehicle's vital mask are rebuilt for every spawned instance.  Shipped body: 0x00469ee4.
-// OPEN (research, 2026-12-08): 372/407 (381 layout), 1226 against 1236 B, after the three links through a named `next` and the
-// link loop reading `vehicleDefinition->auxiliaryNodeIndices` in place (the first getNode parameter and a temporary came back
-// inside the 31-entry cut).  Left, proved by forcing it in the compiler: `ids` and the inner counter are refused registers by
-// STATEMENT DEMAND (reference/BCC32-ALLOCATOR.md, "The demand": a Sethi-Ullman count per statement, a call 3 + its arguments):
... (147 more lines: git diff -W fa47162ed 8abacba77 -- src/game/code/ssVehicleModule.cpp)
```

## 7. `SimGui::HudMtrRadar` 0x00516be4 (src/engine/SimGui/code/ssHudMtrRadar.cpp, 1188 bytes, was DIFF)

2026-12-09 03:37, merge 8abacba77.
- HudMtrRadar::HudMtrRadar matches: chordSquared's difference as one expression into t

```diff
@@ -158,83 +160,19 @@ HudRadarGeometry gHudRadarGeometry[ 2 ];
 // The inlined distance helper of distanceToTargetObject (0x00519488): a copy of a, b subtracted in place,
 // the copy measured with the approximate m_Point3F_lenf (0x0065ec45).
 static inline float hudDistf( const Point3F *a, const Point3F *b )
 {
    Point3F t = *a;
    t -= *b;
    return t.lenf();
 }
 
 // The speed readout's scale, latched on the vehicle the first time it is asked for: an inline whose result
 // onRender loads before the speed factors (0x0051a2f8..0x0051a33b).
 
 //---------------------------------------------------------------------------------------------
 // 0x00516be4, 1188 B.  HudMtrCtrl() (0x00515abc), the two vtables, the speed readout (memset), the two
 // bitmap arrays (vector_new_ldtc_), then the body: +0x2fc, the two font tags, the option vector's 8, 7,
 // +0x2f0, and the one-time geometry fill.
-// OPEN (the constructor, 200/205): only the [1] frame.c10 zero goes through eax where the original uses ecx (the xor
-// is hoisted to the end of the [0] block).  Deleting any one float store between the xor and its use ([0] marker.c7,
-// c8, needle.c3, c4, [1] projectionScale) flips it to ecx; deleting an int store or a float store outside that range
-// does not.  Tried: 0 / 0.0 / 0.0L / -0.0f, double literals at every float store (--each), the float casts dropped,
-// --permute of the [1] frame lines (the stores are scheduled, so source order there is free).  2026-11-24: all five stores
-// are `mov dword [abs],imm32` in the image (no fld/fstp, no computed value); marker.c7/c8 and needle.c3/c4 through an inline
-// two-float setter (as Point2F::set would be): no change, alone or together.
-// OPEN (pass 2, fable): 201/205 (203 layout), 1188 bytes both.  The zero's register follows the NUMBER of float-literal stores
-// between the last call before it ([0] ring.c6's m_sqrt_) and the zero store, with period 3: 4 or 7 stores give the original's
-// ECX, 5 (ours), 6, 8 and 9 do not.  Measured with locators: `[1].frame.c10 = 0.0f;` moved above `[1].frame.projectionScale =
-// 300.0f;` (4 before it: ECX, but the store is then emitted first: emitted order is source order); one, two, three and four
-// duplicated float stores added in the range (only two flips).  So the original has one float literal fewer or two more
-// there than the five its code shows (marker.c7, c8, needle.c3, c4, [1] projectionScale).  No change: integer literals for
-// the floats (`= 300;`, `= 150;`, `= 8;`), `= 0;` / `= false;` for the zero, `2 * 150.0f`, `43.0f / 10.0f`, `4.0f + 0.3f`,
-// `(float) 4.3`, `-( -4.3f )`, the negative ints as `0xffffffe0`, `-0x20`, `(Int32) -32.0f`, Point2I::set for labelAnchor,
-// valueAnchor and captionAnchor (`= Point2I( .. )` is worse, 199).  The chord statements: m_base.h's own inlines, `m_sqrt(
-// m_sqr( c0 ) - m_sqr( c1 >> 1 ) )`, give the original's instructions (the one-operand `imul`) with ESI/EDI/EBP rotated (187
-// layout) and the same EAX zero; `m_sqrt( chordSquared( .. ) )` is 7 bytes longer; a named `Int32 t` for the difference 184.
-// Not tried: what else after that call could add two float temporaries without code (a float local, a conversion).  The unit's
-// header-static series (ten rows, eight LOST) places once this function, the unit's first, matches.
-// OPEN (pass 3, opus): unchanged, 201/205 (203 layout; the other two are the vtable referents).  The zero is not in the
-// allocator's table (`ssm alloc --against`: only this, temporaries and t), so it is the code generator's scratch pick, not
-// a priority.  The same pick after a call with no float store between: m_contacts' `xor edx,edx` right after
-// _vector_new_ldtc_ (0x00516c2d), so the pick starts at EDX and each float-literal store advances it EDX, ECX, EAX: ours
-// (5 stores) EAX, the original's ECX means 1 or 4 advancing stores.  Tried: 5.4f made 4.3f (a repeated constant still
-// advances: EAX), --shapes --climb --beam 3 (13 variants, constlocal and earlyret only: nothing).
-// OPEN (pass 4, opus): unchanged, 201/205.  A pair of float stores through Point2F::set (as locators: `( (Point2F &)
-// gHudRadarGeometry[ 0 ].marker.c7 ).set( 3.009f, 0.84f )`, the same for needle.c3/c4, alone and together): the same output,
-// so set() advances the pick as two stores do.  File-static `const float` for c8, c3, c4: memory loads (worse).
-// OPEN (pass 5, opus): unchanged, 201/205; not retried this round (the lessons' reading stands: the original's round after
-// [1]'s second chord is empty or full where ours is {EDX,ECX}).  Untested idea: one of the five float fields between the chord
-// and the zero declared in the original as a raw 32-bit integer (an integer immediate store makes no request, same bytes).
-// OPEN (colouring pass, opus, 2026-12-02): not a colouring difference: the hunks are a scratch register or one instruction scheduled a place off (layout diff read only; alloc not run).
-// OPEN (pass 6, opus): 201/205 (203).  `alloc --scratch`: requests #32..#36 after the second chord's EAX copy (#31) are the five
-// float stores (marker.c7, c8, needle.c3, c4, [1] projectionScale); the zero #37 is EAX NEW, the original ECX: one request fewer
-// (or two more) between #31 and #37.  Every other request in the function has the original's register.  The members before
-// the `if` cannot matter (#20 and #23 restart the round).  Not tried this pass beyond reading the log.
-// OPEN (pass 7, opus): 201/205.  Proven from the log: the chord's callee-saved copies (#28..#30, EDI/ESI/EBP NEW) leave a
-// full round, so #31 (the one-operand imul's EAX) always leaves {EDX,ECX} whatever the chord's text; the count #32..#36 is
-// the only freedom.  Tried: the second chord's conversion `m_sqrt_(` with no cast, `(float) (Int32)`, `(double)` (same),
-// `(float) (UInt32)` (196); `tick.c1 = tick.c0 = 3;` (a chained integer store loads `mov eax,3`: a request WITH code, so
-// no chained form is it).  PROVEN with a locator (never to commit): any ONE of the five stores written as an integer store
-// of the same bits (`*(UInt32 *) &gHudRadarGeometry[ 0 ].needle.c4 = 0x40accccd;`, or marker.c7, c8, [1] projectionScale)
-// gives MATCH, 205/205, 1188 bytes; two of them do not.  So the original stores one of those five floats by a path that
-// makes no scratch request: an integer-typed store (a field declared or reached as an integer type), or a constant the
-// compiler copies from memory it knows.  `[1].projectionScale = [0].projectionScale * 2` loads (200).  All five fields are
-// read as floats by the matched renderers (marker.c7 - c8, needle.c4 - c3, projectionScale), so the type is float there.
-// OPEN (compiler, 2026-12-02): every float constant store asks the picker (0x41bace..0x41bae1, before the value is looked
-// at): 30 spellings probed (reference/BCC32-ALLOCATOR.md, "Which float constant store asks"); only an integer-typed store
-// of the bits makes no request, or a register held from #34 to #37 that the original's bytes do not show.  Do not try float
-// spellings of these five stores again.
-// OPEN (pass 8, fable): 201/205 (203), unchanged.  `alloc --scratch` read again: after the second chord the round is {EDX,ECX}
-// (#31, the imul's EAX); the zero is ECX with 4 or 7 requests before it, ours has 5.  Checked this pass: every reader of the five
-// fields and of frame.c10 in the unit is a float read (marker.c7 - c8, needle.c4 - c3, `(float) ( width + c8 ) + c10`,
-// projectionScale), so no field is an integer by its type; a pair as ONE 8-byte constant store (the reference says a double
-// store asks once for both halves: `*(__int64 *) &..needle.c3 = 0x40accccd4089999ai64;`, the same for marker.c7/c8, locators)
-// is 201/203 with another wrong register, and neither pair is a round double (0.00140625.., 3686.4004..); c9 and the zero as one
-// 8-byte store 200; the zero as `(float) (Int32) 0` and `8.0f - 8.0f` the same object, `c9 - c9` 199; the second [0] chord
-// written out with no inline (`c2 * c2 - ( c3 >> 1 ) * ( c3 >> 1 )`) 192/195.  Not found: a source for "one request fewer".
-// What is left by the compiler's reading is the zero REQUESTED before [1].projectionScale's store and STORED after c9's (a
-// value made early and kept), which pass 2's reordering does not give (the store moves with the statement); an inline over
-// the frame with its eleven values by value (`hudProbeFrame( gHudRadarGeometry[ 1 ].frame, 300.0f, 0x42, .., 0xa, 0.0f )`,
-// tried for "arguments bound before the body's stores") is the same object as now: constants are asked for at their stores;
-// with the two anchors as Point2I by value 186/199.
 //@WRITTEN 0x00516be4 SimGui::HudMtrRadar::HudMtrRadar
 HudMtrRadar::HudMtrRadar()
 {
```

## 8. `ESCSDelegate::unusedStub1` 0x00461a34 (src/game/code/ssShippedCSDelegate.cpp, 3 bytes, was absent)

2026-12-08 23:56, merge 611bd44e7.
- ESCSDelegate: the three unreferenced stubs after activateTransport

```diff
@@ -1506,16 +1506,37 @@ bool ESCSDelegate::hasTransportNamed(const char *name)
 // Activates the named transport on `port` (CSDelegate::activate); a failure is reported on the console with the
 // delegate's role, the transport, the port and the outcome.  The host screen calls it for "IP" and "IPX".
 //@WRITTEN 0x004619c8 tryConnectWithErrorReport
 bool ESCSDelegate::activateTransport(const char *name, int port)
 {
    bool ok = activate(name, port) != NULL;
    if(!ok)
       Console->printf(SimTagDictionary::getString(IDSTR_SESSION_OPEN),
                       SimTagDictionary::getString(isServer ? IDSTR_LWRCASE_SERVER : IDSTR_LWRCASE_CLIENT), name, port,
                       SimTagDictionary::getString(ok ? IDSTR_OKAY : IDSTR_ERROR));
    return ok;
 }
 
+// 0x00461a34, 0x00461a38, 0x00461a3c: three functions of this unit that return false (`xor eax,eax; ret` each) and that
+// nothing in the image refers to: no call, no jump, no pointer in any table.  What they were is not recoverable from the
+// image; the names are ours.
+//@ 0x00461a34
+bool ESCSDelegate::unusedStub1()
+{
+   return false;
+}
+
+//@ 0x00461a38
+bool ESCSDelegate::unusedStub2()
+{
+   return false;
+}
+
+//@ 0x00461a3c
+bool ESCSDelegate::unusedStub3()
+{
+   return false;
+}
+
 // 0x00461a40, 312 B.  A ping that timed out: if the address is one of the first three master servers ($Inet::Master1..3) the master is
 // reported as not answering and the next configured master is polled (or the end of the list is reported after the third).
 //@WRITTEN 0x00461a40 ESCSDelegate::serverPingTimeout
```

## 9. `ESCSDelegate::unusedStub2` 0x00461a38 (src/game/code/ssShippedCSDelegate.cpp, 3 bytes, was absent)

2026-12-08 23:56, merge 611bd44e7.
- ESCSDelegate: the three unreferenced stubs after activateTransport

```diff
@@ -1506,16 +1506,37 @@ bool ESCSDelegate::hasTransportNamed(const char *name)
 // Activates the named transport on `port` (CSDelegate::activate); a failure is reported on the console with the
 // delegate's role, the transport, the port and the outcome.  The host screen calls it for "IP" and "IPX".
 //@WRITTEN 0x004619c8 tryConnectWithErrorReport
 bool ESCSDelegate::activateTransport(const char *name, int port)
 {
    bool ok = activate(name, port) != NULL;
    if(!ok)
       Console->printf(SimTagDictionary::getString(IDSTR_SESSION_OPEN),
                       SimTagDictionary::getString(isServer ? IDSTR_LWRCASE_SERVER : IDSTR_LWRCASE_CLIENT), name, port,
                       SimTagDictionary::getString(ok ? IDSTR_OKAY : IDSTR_ERROR));
    return ok;
 }
 
+// 0x00461a34, 0x00461a38, 0x00461a3c: three functions of this unit that return false (`xor eax,eax; ret` each) and that
+// nothing in the image refers to: no call, no jump, no pointer in any table.  What they were is not recoverable from the
+// image; the names are ours.
+//@ 0x00461a34
+bool ESCSDelegate::unusedStub1()
+{
+   return false;
+}
+
+//@ 0x00461a38
+bool ESCSDelegate::unusedStub2()
+{
+   return false;
+}
+
+//@ 0x00461a3c
+bool ESCSDelegate::unusedStub3()
+{
+   return false;
+}
+
 // 0x00461a40, 312 B.  A ping that timed out: if the address is one of the first three master servers ($Inet::Master1..3) the master is
 // reported as not answering and the next configured master is polled (or the end of the list is reported after the third).
 //@WRITTEN 0x00461a40 ESCSDelegate::serverPingTimeout
```

## 10. `ESCSDelegate::unusedStub3` 0x00461a3c (src/game/code/ssShippedCSDelegate.cpp, 3 bytes, was absent)

2026-12-08 23:56, merge 611bd44e7.
- ESCSDelegate: the three unreferenced stubs after activateTransport

```diff
@@ -1506,16 +1506,37 @@ bool ESCSDelegate::hasTransportNamed(const char *name)
 // Activates the named transport on `port` (CSDelegate::activate); a failure is reported on the console with the
 // delegate's role, the transport, the port and the outcome.  The host screen calls it for "IP" and "IPX".
 //@WRITTEN 0x004619c8 tryConnectWithErrorReport
 bool ESCSDelegate::activateTransport(const char *name, int port)
 {
    bool ok = activate(name, port) != NULL;
    if(!ok)
       Console->printf(SimTagDictionary::getString(IDSTR_SESSION_OPEN),
                       SimTagDictionary::getString(isServer ? IDSTR_LWRCASE_SERVER : IDSTR_LWRCASE_CLIENT), name, port,
                       SimTagDictionary::getString(ok ? IDSTR_OKAY : IDSTR_ERROR));
    return ok;
 }
 
+// 0x00461a34, 0x00461a38, 0x00461a3c: three functions of this unit that return false (`xor eax,eax; ret` each) and that
+// nothing in the image refers to: no call, no jump, no pointer in any table.  What they were is not recoverable from the
+// image; the names are ours.
+//@ 0x00461a34
+bool ESCSDelegate::unusedStub1()
+{
+   return false;
+}
+
+//@ 0x00461a38
+bool ESCSDelegate::unusedStub2()
+{
+   return false;
+}
+
+//@ 0x00461a3c
+bool ESCSDelegate::unusedStub3()
+{
+   return false;
+}
+
 // 0x00461a40, 312 B.  A ping that timed out: if the address is one of the first three master servers ($Inet::Master1..3) the master is
 // reported as not answering and the next configured master is polled (or the end of the list is reported after the third).
 //@WRITTEN 0x00461a40 ESCSDelegate::serverPingTimeout
```

## 11. `SimGui::SPMainDelegate::loadVehicleDefWithInventory` 0x005426f0 (src/game/code/ssSPMainDelegate.cpp, 492 bytes, was DIFF)

2026-12-08 23:53, merge 0fac66fe2.
- loadVehicleDefWithInventory matches (recycled loop temporaries); damage node links through next

```diff
@@ -413,215 +413,144 @@ void SPMainDelegate::resetLoadingScreenState()
 // A different planet than the one the campaign last loaded: its vehicle definitions and inventory are loaded.
 //@WRITTEN 0x005426b8 SimGui::SPMainDelegate::reloadVehicleDefIfChanged
 void SPMainDelegate::reloadVehicleDefIfChanged()
 {
    const char *loaded = gCampaignRoster.campaign->loadedPlanet;
    if( loaded )
    {
       if( loaded != gSsCurrentMissionBrief->planet )
          loadVehicleDefWithInventory( loaded, gSsCurrentMissionBrief->planet );
    }
    gCampaignRoster.campaign->loadedPlanet = gSsCurrentMissionBrief->planet;
 }
 
 // A different planet than the one the campaign last loaded: the squad's records are marked on the new planet's quota record, and the
 // inventory of every vehicle the squad flies (the chassis, its components and its weapons, counted from the stored vehicle files)
 // is raised into the campaign's stash record, and into the planet's chassis quota for the vehicles beyond what the stash held.
-// OPEN (pass 3, opus): 111/155 (layout 135): sweep d chain kept (`int type`, `if( slot != SS_CAMPAIGN_PLAYER_SLOT && gCampaignRoster.pilots[ slot ] )`, the snapshot test as two `continue`s); one `||` continue: 118.  Left: the entry spill of the second parameter, the planet-name pilot read (`[eax+0x20]` straight from the tested pointer), the three quota loops' pointer order and a `jge` for `jle`.
-// OPEN (pass 2, opus): also tried every order of the four opening declarations and `counted.X[ i ] > stash->X[ i ]` per loop (grid of three): none above 128.
-// OPEN: 128/155 layout, same size. The original spills the second parameter (ecx) to [esp] and reloads it, ours spills the unused first one; the three quota loops differ in pointer registers (original: stash+0x410 by add, +0x10 by lea; third loop compares planet,counted with jge, ours counted,planet with jle); tried: `<` against `>` and `!( <= )` forms per loop, unnamed or `oldPlanet;` first parameter.
-// OPEN (pass 4, opus): 111/155 (135 layout), unchanged.  solve: "@temp20 must outrank @temp17: 5.99 short" (126 at best);
-// in `ssm live` @temp17 is the last loop's stash pointer (ours EBX, original EDX) and @temp1 the planet pointer.  The table has
-// 33 entries and newPlanet sits 31st (prio 1): one more candidate above it would cut it, which is the original's entry spill
-// of ecx.  Tried (scores exact/layout): `Int32 slot;` shared by both slot loops (82/98), one `Int32 i;` for the weapon loop
-// and the quota loops (87/102), each quota loop its own `for( Int32 i ..)` (83/116), the last loop as `j` (96/114), a
-// `weaponCount` local (102/123), stash declared before planet (108/134), the chassis subtraction as `x = x - s` (same),
-// `counted > planet` (same), `if( planet < ( counted -= stash ) )` (102/120); --shapes --climb: nothing.
-// OPEN (pass 5, opus): 112/155 (136 layout).  From the bytes: the snapshot's data is read twice (test, then the call's
-// argument: `mov eax,[eax]`), which one `||` continue gives (ours had kept it in ECX); the pilot is read once ([eax+0x20]
-// off the tested value) where ours re-reads pilots[ slot ]; the quota loops' scratch registers rotate one place from ours.
-// Kept: the `||` and the record id named (`Int32 id`), 111 -> 112.  The `||` alone 102/118; a `CampaignState *pilot`
-// local (continue on the player slot, or `( pilot = .. ) != 0` in the test) reads it once but takes EDI (97..104).  Left:
-// ours homes the unnamed first parameter (EDX) at [esp], the original homes newPlanet (ECX) there and not EDX.
-// OPEN (pass 6, opus): 112/155 (136 layout).  `alloc --scratch` #10: one request more in the original's round = ours
-// re-reads pilots[ slot ] for the call where the original takes `[eax+0x20]` off the tested value.  The first `if` as two
-// nested ifs (`if( slot != SS_CAMPAIGN_PLAYER_SLOT ) { if( gCampaignRoster.pilots[ slot ] ) { .. } }`) gives the first loop
-// byte for byte (read once, planet EDX) and moves the scratch verdict to #40, but 102/125 overall (slot EBX/pointer ESI
-// swapped, the quota loops' registers move; with the componentQuota compare as `counted > stash` 110/121): the 31-entry cut
-// (pass 4).  Also tried: `||` continue (102/118), a `CampaignState *pilot` local (102/125), a `name` local (105/128), the
-// call in the subscript (102/125), `Int32 id; id = ..` (same as now); shapes climb on the nested base returns to `&&`.
-// OPEN (pass 7, opus): 112/155 (136).  The quota loops' pointers are the compiler's (reference/BCC32-ALLOCATOR.md, "Loop
-// strength reduction"): they are stepped last-made first, so the original made counted's pointer before stash's (ours the
-// reverse) and still gave stash's EAX: stash's outranks counted's there.  Tried: `counted.X[ i ] > stash->X[ i ]` per loop
-// (107/133: the order right, the registers swapped), an `Int32 count = counted.X[ i ];` local in loops 1 and 2 (108/132,
-// 105/124: order and stash EAX right, count takes EDX).
-// OPEN (pass 8, opus): colouring: not reached this pass beyond `alloc --against`: the named candidates agree; @temp17 (the last loop's stash pointer) EBX against EDX, and the entry homes (newPlanet ECX against the unnamed EDX) sit at the 31-entry cut (33 entries): see pass 4.
-// OPEN (1.004, opus): 1.004 0x00544c20: the same code (one member offset, [eax] to [eax+0x8]): no evidence.
-// OPEN (pass 9, opus): cut: 33 entries (14 loop-pass, then this c14, the unnamed first parameter c15 (weight 0, #32),
-// newPlanet c16 (1.0, #30), ..; weapons c9 #31 by the aggregate rule).  The original stores ECX and never EDX, so its EDX
-// parameter sits inside the 31 (weight 0: no home) and newPlanet is below it.  Table rewrites: newPlanet out alone 89/155
-// (dist 95, worse); the unnamed parameter in at #29/#0 with newPlanet out 115/155 (dist 66 from 82): the entry homes come
-// right, the scratch rotation in the first loop and the quota loops' pointers stay: no table gives the original by the cut
-// alone.  For the unnamed parameter (0) to outrank newPlanet, newPlanet must weigh 0 or less (address taken: quartered less
-// 3); no natural source found (findPlanetByName takes `const char *` by value).
-// OPEN (pass 10, opus): cut: no rewrite gives the original.  `--table` today: 33 entries, c15 is `@temp32` (weight 0, #32),
-// newPlanet c16 #30, weapons c9 #31.  `--rewrite`: pad@29 89/133, pad@0 89/132 (one address-taken entry to pad with),
-// c15@29 115/138 (dist 66, 3 hunks), with @temp17 (c31) at 10/20/24/27, @temp24 at 17, @temp22/@temp23 at 26: 114..115:
-// the first loop's scratch rotation and the quota pointers stay.  So the cut is not the cause of what is left.
-// OPEN (pass 11, opus): 112/155 (136).  --flow: only the pilots[ slot ] read twice (the original once).  Tried: nested
-// ifs with the id inlined into the subscript (104/128), `if( slot == SS_CAMPAIGN_PLAYER_SLOT ) continue;` then the pilot test,
-// with and without `Int32 id` (102/125), each with `SSMountTypeList weapons;` assigned apart (no change); --shapes
-// forscope,bodydecl,splitcounter,unwrapblock,sharedcounter --climb: 0 steps.
-// OPEN (pass 12, opus): 112/155 (136).  The entry homes: naming the first parameter and mentioning it bare (`const char
-// *vehicleName` + `vehicleName;` at the top, darkstar's unused-parameter idiom, `data; datalen;` in CSDelegate::
-// onConnectionRequested) gives it weight 1, made before newPlanet: newPlanet falls below the cut and is homed as in the
-// original (`mov [esp],ecx; mov edx,[esp]`): 115/155 (138), the entry byte for byte.  Not kept: a bare `x;` is a stand-in by
-// the maintainer's rule; for the reviewer.  On top of it: the loop 3 compare either way round, `counted = counted - stash`, and
-// `counted > stash` in loops 1 and 2 (161-variant grid): no gain (loops 1/2 `>` 110..108).  Loop 3 in words: stash EDX, planet
-// EBX, counted EAX (made stash, counted, planet: stepped planet, counted, stash); ours planet EDX, stash EBX.  `alloc --table`
-// weighs loop 3's pointers counted 36 (@temp0), planet 28 (@temp1), stash 10 (@temp17): no count change puts stash above
-// planet, so the original colours stash first by its demand class or has another loop 3.
-// OPEN (pass 13, fable): 112/155 (136), file unchanged.  PROVED (ssm try, both together): the diagnostic `oldPlanet;` at the top
-// AND the first loop as `if( slot == SS_CAMPAIGN_PLAYER_SLOT ) continue; else if( gCampaignRoster.pilots[ slot ] ) { Int32 id = ..;
-// planet->m_quotaFlags[ id ] = 1; }` gives 134/155 exact = 134 layout at the original's 492 B: the entry, loop 1 and the whole
-// vehicle loop byte for byte (the first 100 instructions), one hunk left (the three quota loops).  Why: `else` after the
-// continue keeps the pilot test at the loop's weight, so the pilots pointer (14: read at 4 and at 2) outranks slot (13) and takes
-// EBX; with no `&&` the second read is the first one's value (EAX, `mov edx,[eax+0x20]`); the named id gives planet EDX.  Without
-// the bare mention the same form is 109/132 (newPlanet stays inside the cut), so it is NOT in the file: it needs the mention of
-// the first parameter (weight 1, made before newPlanet), which is the studio's unused-parameter idiom at its usual place: owner
-// to rule.  The quota loops on that base: their pointers are RECYCLED optimizer temporaries (alloc --ranges: @temp1 = loop 3's
-// counted and loop 5's planet, @temp0 = loop 4's stash and loop 5's counted, @temp3 = loop 4's counted and loop 5's stash; one
-// record, one register), and which loop reuses which depends on the temporaries made before (the `&&` body pairs them otherwise):
-// the original needs {counted4, counted5} EAX, {stash4, stash5} EDX, planet5 a record of its own (EBX), stash3 EAX, counted3 EDX.
-// A compare whose CSE'd operand is a candidate is emitted candidate first (`cmp ebx,esi; jle` for either spelling); the
-// original's loop 5 loads planet first (`cmp edi,esi; jge`).  Tried on that base (scores exact/layout): each loop's compare as
-// `counted > stash`, `!( <= )`, `!( >= )` (79-variant grid: 134 at best, 8 distinct outputs), loop 5 with `Int32 have` (90/129),
-// `have` and `want` (109/131 on the old base: planet loaded first but `cmp esi,edi`), references, `&planet->m[ i ]` (83..100);
-// loop 1 as nested ifs with id (83/121), with a `CampaignState *pilot` (127/127: slot EBX), two continues and the call in the
-// subscript (130/130: pilot EDI), continue / else-if with the call in the subscript (136/136: pilot EDI, planet ECX; the climb's
-// pick), the snapshot test as the twin's `if( length > 0 && data ) { .. }` (the same object); --shapes --climb --beam 3 on the
-// base: that one step only.  `alloc --cut` on the natural bodies: "verdict: nothing" / "rise more pad@0" (112/121).
 //@WRITTEN 0x005426f0 SimGui::SPMainDelegate::loadVehicleDefWithInventory
-void SPMainDelegate::loadVehicleDefWithInventory( const char *, const char *newPlanet )
+void SPMainDelegate::loadVehicleDefWithInventory( const char *oldPlanet, const char *newPlanet )
 {
+   oldPlanet;
    SaveGame::Inventory *planet = gCampaignRoster.campaign->findPlanetByName( newPlanet );
    SaveGame::Inventory *stash = &gCampaignRoster.stashVehicleQuota;
    SaveGame::Inventory counted;
    ssClearVehicleQuotaRecord( &counted );
 
    for( Int32 slot = 0; slot < SS_CAMPAIGN_SQUAD_SLOT_COUNT; slot++ )
    {
-      if( slot != SS_CAMPAIGN_PLAYER_SLOT && gCampaignRoster.pilots[ slot ] )
+      if( slot == SS_CAMPAIGN_PLAYER_SLOT )
+         continue;
+      else if( gCampaignRoster.pilots[ slot ] )
       {
          Int32 id = gCampaignRoster.findRecordIdByName( gCampaignRoster.pilots[ slot ]->name );
          planet->m_quotaFlags[ id ] = 1;
       }
    }
 
    for( Int32 slot = 0; slot < SS_CAMPAIGN_SQUAD_SLOT_COUNT; slot++ )
    {
       SSCampaignVehicleSnapshot &snapshot = gCampaignRoster.vehicles[ slot ];
       if( snapshot.length <= 0 || !snapshot.data )
          continue;
       Vehicle *vehicle = static_cast<Vehicle *>( loadPersistentFromMemory( snapshot.length, snapshot.data ) );
       counted.m_chassisQuota[ vehicle->definitionId ]++;
... (108 more lines: git diff -W 1478c3735 0fac66fe2 -- src/game/code/ssSPMainDelegate.cpp)
```

## 12. `SimGui::HostDelegate::loadTeamDisableSettings` 0x0053568c (src/game/code/ssHostDelegate.cpp, 780 bytes, was DIFF)

2026-12-08 22:37, merge 1478c3735.
- HostDelegate::loadTeamDisableSettings: MATCH, one ActiveCtrl pointer for the four fields

```diff
@@ -797,150 +797,109 @@ void HostDelegate::populateGameTypeList()
 //@WRITTEN 0x005355ec SimGui::HostDelegate::updateMissionPreview
 void HostDelegate::updateMissionPreview()
 {
    Control *content = m_canvas->getContentControl();
    GuiComboBox *combo = static_cast<GuiComboBox *>( m_canvas->getContentControl()->findControlWithTag( IDSTR_SCENARIO ) );
    GuiTextList *list = combo->getContentTextList();
    BitmapCtrl *preview = static_cast<BitmapCtrl *>( content->findControlWithTag( IDSTR_PREVIEW ) );
    const char *mission = list->getSelectedText();
    preview->setVisible( mission != 0 );
    if( mission )
    {
       char buf[ 256 ] = "prev_";
       strcat( buf, mission );
       strcat( buf, ".bmp" );
       preview->setBitmap( buf );
    }
 }
 
 // Enables the screen's team and transport controls to fit the chosen game type and connection type: the team check boxes (container 0x22ea9)
 // only for a team game, each re-read from its $server::DisableTeam* switch; the two port fields (0x1fc37, 0x1fd59) for the transports carried.
-// OPEN: 209/231 (layout 228). Original keeps `content` on the stack ([esp]) and the loop's `teams` pointer in ebp; ours puts teams on the stack. ssm try: --probe, each findControlWithTag via m_canvas->getContentControl() (per site and both udp/ipx): all worse.  Round 75: the original's
-// frame has an untouched slot after text ([esp+0x58], teams' own slot, its value in ebp); tried SimSet/SimGroup iterators and types,
-// ++i, i declared before the loop, nameCtrl reused for the team list (worse), teams declared beside udpPort or after text,
-// text[81/82/84/256], --probe again: no change.
-// OPEN (pass 3, opus): 209/231, 228 layout.  The loop's jumps now go where the original's do (a non-button reaches setUpdate,
-// `if( !teamGame ) continue;`), no score change.  `ssm live`: teams in a slot (weight 5 by the model: 1+1+3), the original's
-// EBP; `--against` cannot show it (it lists only our occupants).  Bare `teams;` mentions as locators: +1 loop mention (8)
-// or +1 loop +1 outer (9): still a slot; +2 loop (11): teams EDI and button EBP (the original: button EDI, teams EBP), so
-// no count gives the original's order.  The untouched [esp+0x58] after text says teams also has a frame home, which a
-// register variable here does not get: what the original declares there is not found.
-// OPEN (pass 4, opus): unchanged, 209/231 (228).  Bytes-first gives this body (nameCtrl and the team list share EBP in the
-// original; the loop's end() is `lea eax,[ebp+0x4c]`, the objectList through teams).  `alloc --against --solve --solve-budget
-// 150`: teams (priority 6) gets no register although nameCtrl (3) gets EBP; no single change of the table helps (150 of 376).
-// OPEN (pass 5, opus): unchanged.  `alloc --frame`: both frames 92 bytes; ours has teams' home at [esp+0x8] and text at 0xc,
-// the original text at 0x8 and 4 bytes after it nothing touches: teams in EBP there (no home), the 4 bytes a dead slot or a
-// longer buffer.  Tried `char text[ 84 ]` (207/228) with `i != teams->end()` (209/227, 207/227): no gain.
-// OPEN (pass 6, opus): not a small aggregate: the 4 bytes lie after `text`, a pass-2 home (over 10 bytes), and every home of
-// 10 bytes or less is laid out in pass 1, before text; so they are an expression temporary or the tail of a pass-2 record.
-// Dead `struct { Int32 v; } pad;` or `struct { Int32 a, b, c; } pad;` after text: 207/228 (teams still evicted).  What is
-// left is teams' register (EBP in the original), not a memory variable.
-// OPEN (colouring, 2026-12-02): reference/BCC32-ALLOCATOR.md "The colouring": teams loses by demand, not priority: the
-// four `button->active = !Console->getBoolVariable( .. )` statements need 3 scratch registers (0x1dc7), and when teams is
-// coloured button EDI, i ESI, teamGame EBX and the loop's <temp> EAX (entry 2, coloured among the first three) leave
-// EDX, ECX, EBP: three, not more than three.  The original's <temp> is not among the first three (or not live there).
-// Tried: `if( !button->active )`, `teamGame == false`, a SimSet teams: no gain.
-// OPEN (pass 7, opus): colouring (model right): the loop's <temp> (the end() list address, w 12, demand 2) is entry 2, coloured among the first three ahead of teamGame (11); teams (demand 3) then finds EDX ECX EBP.  Had the <temp> ranked below the top three, teams (demand 3) would be coloured before it and get EBP from four free.  Tried: each `button->active = !Console->getBoolVariable( .. )` as `{ bool disabled = ..; button->active = !disabled; }` (the same code), `.. == false` (205), teamGame as `= false; if( type && .. ) = true` (220), `if( type ) teamGame = ..` (220), `type ? .. : false` (225).
-// OPEN (pass 8, opus): 209/231 (228).  --flow: same computation up to the frame; --class: both stepping pointers of the
-// end() loop are the programmer's (no counter).  Not reworked this pass; pass 7's lead (the end() temporary ranked among
-// the first three) stands.
-// OPEN (pass 9, opus): 209/231 (228): two hunks, both teams' home (the original EBP: `mov esi,[ebp+0x58]`, `lea eax,
-// [ebp+0x4c]` each test).  `--shapes declmove,declswap,wrapblock,bodydecl,forscope,earlyblock,forwhile --climb --beam 3`
-// (30 variants): nothing.
-// OPEN (pass 10, opus): (B) demand, proved.  `alloc --rewrite 'c12@2,c16@4'` (teamGame above the end() <temp> c0, so the
-// <temp> leaves the first three; teams above content, so teams is coloured first in the demand-3 group and finds EAX EDX
-// ECX EBP free) gives 229/231, layout 231, 780 B: only the frame (88 against 92).  Source half found: nameCtrl reused for the
-// team list (`nameCtrl = static_cast<ActiveCtrl *>( ..findControlWithTag( IDSAA_TEAM_LIST ) ); for( i = nameCtrl->begin();
-// i < nameCtrl->end(); .. )`: the original's EBP holds both; 3 + 6 = 9 outranks content's 8) with `char text[ 84 ]` and
-// `--rewrite pad@0` is MATCH.  Left: an entry above 12 with no code (a phantom) or teamGame two top-level mentions heavier
-// (13; one more ties the <temp>, which was made first); the merge alone 182/221 (796 B), so not committed.  Tried: teamGame
-// as `= false; if( .. ) = true`, `?:`, `if( type ) ..`, if/else (220-225, other code); `if( !NoAutoCreate ) { .. }` for the
-// early return, with and without the merge, text 80/84 (217 or 228).
 //@WRITTEN 0x0053568c SimGui::HostDelegate::loadTeamDisableSettings
 void HostDelegate::loadTeamDisableSettings()
 {
    Control *content = m_canvas->getContentControl();
    if( content->getTag() == IDSTR_HOST_MENU )
    {
       GuiComboBox *combo = static_cast<GuiComboBox *>( m_canvas->getContentControl()->findControlWithTag( IDSTR_SCENARIO ) );
       GuiTextList *list = combo->getContentTextList();
       ActiveCtrl *nameCtrl = static_cast<ActiveCtrl *>( content->findControlWithTag( IDSTR_CREATE_SERVER ) );
       bool udpPort;
       bool ipxPort;
-      char text[ 80 ];
+      char text[ 82 ];
       static_cast<TextEdit *>( content->findControlWithTag( IDSTR_NUM_PLAYERS_ALLOW ) )->getText( text );
       combo = static_cast<GuiComboBox *>( m_canvas->getContentControl()->findControlWithTag( IDSTR_GAME_TYPE ) );
       list = combo->getContentTextList();
       const char *type = list->getSelectedText();
       bool teamGame = type && strcmp( type, SimTagDictionary::getString( manager, IDSTR_TEAM_PLAY ) ) == 0;
-      ActiveCtrl *combatLimit = static_cast<ActiveCtrl *>( content->findControlWithTag( IDEDT_TEAM_COMBAT_VALUE ) );
-      combatLimit->active = teamGame;
-      combatLimit->setUpdate();
-      ActiveCtrl *massLimit = static_cast<ActiveCtrl *>( content->findControlWithTag( IDEDT_TEAM_MASS ) );
-      massLimit->active = teamGame;
-      massLimit->setUpdate();
+      ActiveCtrl *ctrl = static_cast<ActiveCtrl *>( content->findControlWithTag( IDEDT_TEAM_COMBAT_VALUE ) );
+      ctrl->active = teamGame;
+      ctrl->setUpdate();
+      ctrl = static_cast<ActiveCtrl *>( content->findControlWithTag( IDEDT_TEAM_MASS ) );
+      ctrl->active = teamGame;
+      ctrl->setUpdate();
       nameCtrl->active = list->getSelectedText() != 0;
       nameCtrl->setUpdate();
       combo = static_cast<GuiComboBox *>( m_canvas->getContentControl()->findControlWithTag( IDCBX_CONNECTION_LIST ) );
       list = combo->getContentTextList();
       const char *transport = list->getSelectedText();
       udpPort = false;
       ipxPort = false;
       if( stricmp( transport, SimTagDictionary::getString( IDSTR_UDP ) ) == 0 )
          udpPort = true;
       else if( stricmp( transport, SimTagDictionary::getString( IDSTR_IPX ) ) == 0 )
          ipxPort = true;
       else
       {
          udpPort = true;
          ipxPort = true;
       }
       if( Console->getBoolVariable( "$Gui::NoAutoCreate", false ) )
          return;
       Control *teams = m_canvas->getContentControl()->findControlWithTag( IDSAA_TEAM_LIST );
       for( Control::iterator i = teams->begin(); i < teams->end(); i++ )
       {
          // As shipped: a control that is not a button reaches setUpdate with a null pointer (the null test jumps
          // to the call at 0x00535931); a button outside a team game is skipped before it.
          GuiButton *button = dynamic_cast<GuiButton *>( *i );
          if( button )
          {
             button->active = teamGame;
             if( !teamGame )
... (46 more lines: git diff -W e32b36b8b 1478c3735 -- src/game/code/ssHostDelegate.cpp)
```

## 13. `SSAiTaskOwner::computeBearingToTarget` 0x0042bb08 (src/game/code/aiManeuverFiring.cpp, 276 bytes, was DIFF)

2026-12-08 21:52, merge e32b36b8b.
- SSAiTaskOwner::computeBearingToTarget: MATCH, the owner read through the task twice, engine inlines

```diff
@@ -3103,297 +3090,272 @@ bool ssAiTargetFacesAwayFromOwner( void *t )
 //---------------------------------------------------------------------------------------------
 // 0x0042bab4  dispatchManeuverByType    82 B, 25 instructions, ret at 0x0042bb05.
 //
 // __fastcall, `this` in EAX, bare `ret`. A jump table at ds:0x0042bac6, SEVEN entries, read;
 // index 0 falls straight through to the `ret` and so does anything above 6. Each arm is `call` +
 // `ret`.
 //
 // *** CORRECTED: "SO EVERY CALLEE TAKES `this` IN EAX AND NOTHING ELSE" WAS WRONG, AND *** IT WAS
 // WRONG IN THE DIRECTION THAT SILENTLY DROPS AN ARGUMENT. ***  This line used to read that way,
 // and the paragraph below used to be headed "THE SECOND ARGUMENT IS NEVER READ". The premise is
 // true -- nothing in these 25 instructions touches DL or EDX -- but the conclusion runs backwards.
 // An arm that is `call X ; ret` does not CONSUME the register state, it FORWARDS it, and not
 // touching DL is precisely what makes the forwarding work.
 //
 // MEASURED, at both ends of the chain:
 //     0x0042a5e2   computeApproachHeadingForState   `mov dl,0x1` immediately before the call
 //     0x0042bae8   arm index 2                      `call 0x0042c304 ; ret`, DL untouched
 //     0x0042c304   fwd_updateMaintainRangeTask      six instructions, none of them touching EDX
 //     0x0042bc2a   updateMaintainRangeTask          `mov BYTE PTR [ebp-0x1],dl`   <- IT IS READ
 //
 // So DL is a live second argument that travels caller -> dispatcher -> arm -> callee, and at least
 // arm 2's target reads it.  inc/ssAiManeuver.h:490 declares ssAiFwdUpdateMaintainRangeTask with ONE
 // parameter and that declaration is short by this one; the call below still passes one argument
 // because changing the signature changes the mangled name, and that is a separate batch's work. ***
 // DO NOT TRANSCRIBE ANY OF THE SIX ARMS AS A ONE-ARGUMENT FUNCTION WITHOUT CHECKING ITS OWN ***
 // PROLOGUE FOR A DL READ.
 //
 // The second parameter is kept on THIS function for the original and still-correct reason: a
 // compiler does not emit a dead `xor edx,edx` at a call site (setTaskTargetAndStamp passes 0 at
 // 0x0042b2cf), so the shipped declaration has one.
 //---------------------------------------------------------------------------------------------
 //
 // ROUND 13: ALL SIX ARMS NOW RECEIVE DL.  Their own prologues read it (inc/ssAiManeuverDecl.h
 // and inc/ssAiManeuverB.h give the instructions), so the forwarded byte is their second argument.
 // Arms 1-3 are P2's (ssAiManeuverB.cpp).
 void ssAiDispatchManeuverByType( void *t, UInt8 go )
 {
    SSAiTaskOwner *task = (SSAiTaskOwner *) t;
    switch( task->stateBlock.state )                               // 0x0042bab4, cmp 6 / ja
    {
       case 1:  ssAiComputeManeuverHeading( task, go );       break;   // 0x0042bae2 -> 0x0042c324
       case 2:  ssAiFwdUpdateMaintainRangeTask( task, go );   break;   // 0x0042bae8 -> 0x0042c304
       case 3:  ssAiInitManeuverStateDefaults( task, go );    break;   // 0x0042baee -> 0x0042c7ec
       case 4:  task->updateOwnerRelativeGeometry( go );  break;   // 0x0042baf4 -> 0x0042d80c
       case 5:  task->updateManeuverStateAndTarget( go ); break;   // 0x0042bafa -> 0x0042ca8c
       case 6:  ssAiApplyAttackManeuver( task, go );          break;   // 0x0042bb00 -> 0x0042def0
       default: break;                                             // 0x0042bb05, index 0 and > 6
    }
 }
 
 //---------------------------------------------------------------------------------------------
 // 0x0042bb08  computeBearingToTarget    261 B + 12 B pool, 81 instructions, bare `ret` at 0x0042bc0c.
 //
 // __fastcall, `this` in EAX, returns ST0.  The owner's forward row with z zeroed (an INTEGER store
 // at 0x0042bb34) against the direction to the target with z zeroed (0x0042bb79), the latter
 // normalised; a target straight above or below (x and y both == 0.0f) returns 0.0f.  The acos is
 // returned as the helper left it -- no `fstp` to a float slot between 0x0042bc00 and the `ret`.
 //---------------------------------------------------------------------------------------------
-// OPEN (pass 1, opus): 79/79 of 83 without the stand-in: the target-position copy into d goes through EBX in the
-// original, ECX in ours.  ssm alloc --solve: "no change of priorities improves: not allocation order"; --scratch: #10
-// `mov ecx,[edx]` "not explained by the round": ECX is busy in the original, i.e. op (ECX) stays alive past the copy --
-// a live-range difference, one mention of op after bearingSub3 with no code.  Tried (alone): the matched siblings'
-// form `Point3F d = <target>->transform.p; d -= *op;` (ssAiShouldEngageCurrentTarget, ssAiTargetFacesAwayFromOwner)
-// 57/72; `d = *p1Pos( target ); d -= *op;` 57/72; `Point3F d = *tp; d -= *op;` 57/72; `Point3F d = *tp - *op;` 40/69;
-// `d = *tp - *op;` 37/60; `Point3F d; d = <target>->transform.p; d -= *op;` 52/67; climb (readlocal..asgncond) 0 steps.
-// Left: what the original does with op after the subtraction (nothing in the bytes reads it).
-// OPEN (pass 2, opus): not a handle class: op lives in ECX in the original, and a class-typed local is always a memory
-// variable (homed, reloaded).
-// OPEN (1.004, opus): 1.004 0x0042cfb4: the same code: no evidence.
-// OPEN (pass 3, opus): not order: every instruction in the original's order; 0x0042bb43's copy register (EBX against ECX)
-// is a live range (op alive past `mov eax,ecx`), not rule 1 or 2: the inline's three parameters are bound in the same order
-// in both.  Nothing new run.
-// OPEN (pass 4, opus): `alloc --ranges` (model right for 12 of 12): the inline's p (<temp> EAX, line 3215) is op's copy and op
-// (ECX) dies at that binding, so the d copy takes ECX; the original's ECX is busy through the copy.  Tried: the helper's
-// parameters as (d, a, p) called (d, tp, op) 53/68; references with `d = a; d -= p;` inside 77; `const Point3F &op` /
-// `&tp` reference locals passed by address 79 (same code); `--shapes --climb --beam 3` (69 variants) 0 steps.
 //@WRITTEN 0x0042bb08 ssAiComputeBearingToTarget
-float ssAiComputeBearingToTarget( void *t )
+float SSAiTaskOwner::computeBearingToTarget()
 {
-   Vehicle *owner = ssAiTaskOf( t )->profile.owner;
    float c;
    float clamped;
-   SimMovement *mv = owner;
-   TMat3F *m = &mv->transform;
-   Point3F *op = &owner->transform.p;
 
+   // The owner is read through the task both times, as faceTarget() reads it: the second read is the first one's
+   // load, held in ECX across the copy of the target's position (so that copy goes through EBX).
    Point3F fwd;                                                   // [esp+0x08], 0x0042bb1d
-   fwd.x = m->m[ 1 ][ 0 ];
-   fwd.y = m->m[ 1 ][ 1 ];
-   fwd.z = m->m[ 1 ][ 2 ];
+   profile.owner->transform.getRow( 1, &fwd );
    fwd.z = 0.0f;                                                  // 0x0042bb34
 
-   Point3F *tp = &ssAiTaskOf( t )->targetBlock.target->transform.p;
-   Point3F d;                                                     // [esp+0x14], 0x0042bb43
-   bearingSub3( d, op, tp );                                      // 0x0042bb57 `fld ; fsubr`
+   Point3F d = targetBlock.target->transform.p;                   // [esp+0x14], 0x0042bb43
+   d -= profile.owner->transform.p;                               // 0x0042bb57 `fld ; fsubr`
    d.z = 0.0f;                                                    // 0x0042bb79
-   // OPEN (pass 3, opus): colouring: the inline's p is op's copy in EAX while op stays in ECX through the d copy (EBX the copy temp): op is live past bearingSub3 in the original.  Tried in a grid: tp written in the argument, op written as &owner->transform.p in the argument, op const or through mv (79 at best, as now).
-   // OPEN (stand-in removed 2026-12-02): `(void) op;` stood here and gave MATCH: a locator (one more counted use of op), not source.  Its note: the shipped code mentions op once more (ssm try --probe); no code.  Tried: (a) nested `if( d.x == 0.0f ) if( d.y == 0.0f )` (DIFF); (b) op is a local, not a receiver; (c) op inlined as &owner->transform.p or &mv->transform.p (DIFF)
 
    // 0x0042bb7d / 0x0042bb8c.  `fcomp 0.0f ; jne` twice -- ZF tests, TRUE WHEN UNORDERED.
    if( d.x == 0.0f && d.y == 0.0f )
       return 0.0f;                         // 0x0042bb9b
 
-   m_Point3F_normalizef( &d );                                    // 0x0042bba8
+   d.normalizef();                                                // 0x0042bba8
 
    // 0x0042bbae.  `push ecx`(&fwd) then `push eax`(&d): d is argument one.
-   c = m_asm_dot3( &d, &fwd );                              // 0x0042bbb8
+   c = m_dot( d, fwd );                                           // 0x0042bbb8
    clamped = ( c >= 1.0f )
           ? 1.0f
           : ( ( c <= -1.0f ) ? -1.0f : c );                           // 0x0042bbc3 .. 0x0042bbf2
 
... (188 more lines: git diff -W 95ac9713c e32b36b8b -- src/game/code/aiManeuverFiring.cpp)
```

## 14. `updateVehicleStatValue` 0x00479cec (src/game/code/ssVehicleModule.cpp, 456 bytes, was DIFF)

2026-12-08 21:52, merge e32b36b8b.
- Merge: the four stat-cap functions and computeBearingToTarget match

```diff
@@ -10532,283 +10532,180 @@ void Vehicle::resolveScriptNames()
 //---------------------------------------------------------------------------------------------
 // E1 -- 0x00479c7c, 109 bytes.
 //
 //     0x00479c8b  mov eax,[edi+0x44] ; call 0x0058f1f8   ; SimManager::isServer
 //     0x00479c95  jne +0x1f ; else xor eax,eax ; ret     ; A CLIENT RUNS NOTHING
 //     0x00479c9b  lea ebx,[ebp+0x14]                     ; &va_arg[0]
 //     0x00479c9e  mov eax,edi ; call 0x00479a98          ; fnResolve
 //     0x00479ca5  mov edx,[ebp+0x10] ; mov eax,[edx]     ; *fn
 //     0x00479caa  test eax,eax ; je -> return 0
 //     0x00479cb2  mov [ebp-0x40],eax                     ; argv[0] = *fn
 //     0x00479cb5  edx=1 ; eax=&[ebp-0x3c]                ; &argv[1]
 //     0x00479cbd  while (argc > edx) { ebx+=4; *eax=[ebx-4]; edx++; eax+=4; }
 //     0x00479cd1  push 0 ; lea ecx,[ebp-0x40] ; edx=argc ; eax=ds:0x00712b34 ; call 0x005e3678
 //
 // The entry's trap reads: "THE COPY LOOP IS DEAD.  It fills a local array that execute() is never
 // passed -- execute gets &argv, the caller's own vector.  Transcribing the copy as if it mattered
 // invents a truncation at 15 arguments that the shipped code does not have."  Three bytes refute it:
 //
 //     0x00479cb2   mov  DWORD PTR [ebp-0x40],eax        <- argv[0] is written at ebp-0x40
 //     0x00479cba   lea  eax,[ebp-0x3c]                  <- the copy destination is ebp-0x3c
 //     0x00479cd3   lea  ecx,[ebp-0x40]                  <- execute is handed ebp-0x40
 //
 // ebp-0x40 and ebp-0x3c are the first two slots of ONE array and that array is what execute gets.
 // `ebx` -- the caller's vector -- is the copy's SOURCE, not its destination, and is never passed
 // anywhere.  Transcribing the loop as dead would hand the console an array holding one pointer and
 // twelve words of uninitialised frame whenever argc > 1, which is EVERY observed call site.
 //
 // THE ARRAY IS SIXTEEN SLOTS, not fifteen: `add esp,0xffffffc0` reserves 0x40 bytes at ebp-0x40.
 // That is exactly SimTrigger::callScript's `const char *argv[16]` in
 // common/Sim/Code/simTrigger.cpp:144 -- a second source, sharing no basis with the disassembly,
 // agreeing on the size and on the whole shape of the routine.
 //
 // AND THERE IS NO BOUND CHECK.  The shipped loop compares only against argc, so argc > 16 walks off
 // the frame.  A clamp is added below and marked, because reproducing a stack smash is not
 // transcription.  NO CALL SITE CAN REACH IT: all 29 sites in the image push a literal argc, and the
 // histogram is 8 x 2, 14 x 3, 6 x 4, 1 x 5 (the 5 is notifyArtilleryFired, 0x0047af33).  The
 // clamp is therefore unobservable, which is the only reason it is acceptable.
 //
 // It is tested BEFORE fnResolve, so a client does not even rebuild its name table here.
 //
 // WHAT TRIBES' ENGINE HAS AND THE SHIPPED CODE DOES NOT: SimTrigger::callScript tests
 // `netFlags.test(SimNetObject::Ghostable)` between the server guard and fnResolve and returns NULL
 // for a ghost.  There is no such test in the 109 bytes.  Noted so the reference is not copied in.
 //
 // 2026-10-06 (PS22): REWRITTEN AS THE SHIPPED BODY, byte-exact (tools: BUILD_TU_OUT compile vs the
 // image, fixups masked).  It is SimTrigger::callScript without the Ghostable test: the manager's
 // own isServer() (0x0058f1f8 on [obj+0x44]), va_start taken before fnResolve (0x00479c9b), the
 // sixteen-slot argv, and Console->execute( argc, argv ) with its default privilege 0 (the `push 0`).
 // The resolver now invokes the recovered native lookup for all thirteen script names.
 //@WRITTEN 0x00479c7c ssCallVehicleScript
 const char * __cdecl ssCallVehicleScript( void *obj, Int32 argc, char **fn, ... )
 {
    if( !( (SimObject *) obj )->getManager()->isServer() )    // 0x00479c8b..0x00479c95
       return 0;                                              // 0x00479c97
 
    const char *argv[ 16 ];                                   // [ebp-0x40]
    va_list     args;
    va_start( args, fn );                                     // 0x00479c9b
 
    ( (Vehicle *) obj )->resolveScriptNames();                // 0x00479ca0
    if( !*fn )                                                // 0x00479caa
       return 0;                                              // 0x00479cae
 
    argv[ 0 ] = *fn;                                          // 0x00479cb2
    for( int i = 1; i < argc; i++ )                           // 0x00479cbd..0x00479ccf
       argv[ i ] = va_arg( args, const char * );              // 0x00479cc4
    va_end( args );
    return Console->execute( argc, argv );                    // 0x00479cd1..0x00479cdd
 }
 
-#define SS_STAT_ROUND1( x ) ( (long double) (Int32) ( ( ( x ) + 0.05f ) * 10.0f ) * 0.1L )
+// A stat rounded to one decimal.  The quotient is a float: the left side of a comparison of two of them is spilled across
+// the right side's __ftol as 4 bytes, between the two truncations' ints ([ebp-4], [ebp-8], [ebp-0xc]).
+#define SS_STAT_ROUND1( x ) ( (Int32) ( ( ( x ) + 0.05f ) * 10.0f ) / 10.0f )
 
 // 0x00479cec, 456 B, `ret 0xc`: does the vehicle's loadout pass the server's three stat caps?  Each cap is skipped when zero;
 // the definition's own mass capacity ([findVehicleDefinition( [v+0x200] )+0x5c], NOT null-tested) is tested on EVERY call, between
 // the tech level and the mass cap.  Every comparison is between the two values rounded to one decimal.
-// OPEN (also ssVehicleStatsFitCaps, WarningTag, AddWarningTag): all differ only in stack slots.  The original has three: [ebp-4] int, [ebp-8]
-// float `have`, [ebp-0xc] int, one `have` slot shared by every block, and `fcomp [have]` with the cap side left on the FPU.  Ours puts
-// `have` first and reuses one int slot.  Tried: function-level and block-level have, const or not, have declared after the call, no have
-// (`a < b` and `b > a`: slot order then right, but the spill is a TBYTE, 4 bytes more), `(float)` casts, an inline helper (float or
-// long double, param order both ways, a local in it), named int temps, the macro as inline. --probe run.  2026-11-24 (FitCaps):
-// float inline taking the Int32 truncation, with and without `have`, both comparison orders; `Int32 v; float have; Int32 c;`
-// declared in the slot order: none moves a slot (51-80 of 86).
-// Also tried (AddWarningTag): inline bool over( float have, const float &cap ) (Borland substitutes inline parameters lazily, so
-// the cap side is then evaluated first), inline float round( float ) with an Int32 local, inline tenths( Int32 ) taking the
-// truncation as its parameter, (float) casts on either side (the cast is dropped and the spill is a TBYTE): none better.
-// 2026-11-24 (FitCaps): a float-returning inline (with and without an Int32 local, 0.1L / 0.1 / / 10.0f) used both with `have`
-// and as `round( vehicle side ) > round( cap )` with no local: the plain inline is unchanged, the one with a local is 296 bytes.
-// OPEN (pass 2, opus): class 4 (135/136 layout: frame only, `add esp,-0xc` and the slots).  Tried on the first block:
-// `if( ( have = ROUND( techLevel ) ) > ROUND( capTech ) )` and `if( ROUND( capTech ) < ( have = ROUND( techLevel ) ) )`
-// (both 125 layout, 464 bytes: the cap side is evaluated first and spilled as a TBYTE).  No Tribes text for the rounding.
-// OPEN (pass 3, opus): 122/136, layout 136/136, with the definition's mass as its own `const float limit` (as in
-// ssVehicleStatsWarningTag; chain g split any one of the four).  Left: slots: the original int [ebp-4], have [ebp-8], int
-// [ebp-0xc]; ours have [ebp-4], limit [ebp-8], both ints [ebp-0xc].  Splitting two or more blocks: 113.
-// OPEN (frame, 2026-12-02; all four): read with the frame allocator (reference/BCC32-ALLOCATOR.md, "The frame (stack slots)":
-// memory variables are homed in declaration order from [ebp-4], the int stored for `fild` is an expression temporary below
-// every home and reused by every statement).  So the original's [ebp-4] is a function-level Int32 that lives in memory,
-// declared before ONE function-level `float have` ([ebp-8], the limit block's too), and [ebp-0xc] is the cap side's
-// temporary.  Locator: `volatile Int32 n; float have;` with `n = ( x + 0.05f ) * 10.0f; have = n * 0.1L;` in each block
-// gives MATCH in all four (136, 86, 140, 88); not kept (volatile).  Without it n takes EAX (72/86).  No natural form found
-// that keeps an Int32 in memory with no code: it needs its address taken, an asm mention or an aggregate.
-// OPEN (pass 4, opus; all four): an aggregate is not it.  On FitCaps (80/86): `Int32 n;` with `(void) &n;` MATCH (an
-// address-taken scalar); `struct { Int32 v; } n;` 62, a union 62, `Int32 n[ 1 ];` 62, a local struct with an inline set() 57
-// or get() 62, `div_t` (quot) 53, `Point2I` (x) 53, `BitSet32` 60.  An aggregate member's value is copy-propagated (`mov
-// [n],esi; mov [t],esi; fild [t]`) where the original does `fild [ebp-4]` from the variable.  No signed 4-byte class with
-// conversions exists here or in darkstar.  Left: what takes n's address with no code.
-// OPEN (pass 6, opus): (D), the address, proved on ssVehicleStatsFitCaps (`--rewrite -n` MATCH, no ranking does); see there.
 //@WRITTEN 0x00479cec updateVehicleStatValue
 bool updateVehicleStatValue( Vehicle *vehicle, float capTech, float capMass, float capCombat )
 {
-   float have;
    m_fpuSetControlState( 0x0f7f );                                          // 0x00479cf5..0x00479cff
    if( capTech != 0.0f )                                                     // 0x00479d00
    {
-      have = SS_STAT_ROUND1( vehicle->techLevel );                           // 0x00479d0e..0x00479d33
-      if( SS_STAT_ROUND1( capTech ) < have )                                 // 0x00479d36..0x00479d5e
+      if( SS_STAT_ROUND1( vehicle->techLevel ) > SS_STAT_ROUND1( capTech ) ) // 0x00479d0e..0x00479d5e
... (182 more lines: git diff -W 95ac9713c e32b36b8b -- src/game/code/ssVehicleModule.cpp)
```

## 15. `ssVehicleStatsFitCaps` 0x00479eb4 (src/game/code/ssVehicleModule.cpp, 260 bytes, was DIFF)

2026-12-08 21:52, merge e32b36b8b.
- Merge: the four stat-cap functions and computeBearingToTarget match

```diff
@@ -10532,283 +10532,180 @@ void Vehicle::resolveScriptNames()
 //---------------------------------------------------------------------------------------------
 // E1 -- 0x00479c7c, 109 bytes.
 //
 //     0x00479c8b  mov eax,[edi+0x44] ; call 0x0058f1f8   ; SimManager::isServer
 //     0x00479c95  jne +0x1f ; else xor eax,eax ; ret     ; A CLIENT RUNS NOTHING
 //     0x00479c9b  lea ebx,[ebp+0x14]                     ; &va_arg[0]
 //     0x00479c9e  mov eax,edi ; call 0x00479a98          ; fnResolve
 //     0x00479ca5  mov edx,[ebp+0x10] ; mov eax,[edx]     ; *fn
 //     0x00479caa  test eax,eax ; je -> return 0
 //     0x00479cb2  mov [ebp-0x40],eax                     ; argv[0] = *fn
 //     0x00479cb5  edx=1 ; eax=&[ebp-0x3c]                ; &argv[1]
 //     0x00479cbd  while (argc > edx) { ebx+=4; *eax=[ebx-4]; edx++; eax+=4; }
 //     0x00479cd1  push 0 ; lea ecx,[ebp-0x40] ; edx=argc ; eax=ds:0x00712b34 ; call 0x005e3678
 //
 // The entry's trap reads: "THE COPY LOOP IS DEAD.  It fills a local array that execute() is never
 // passed -- execute gets &argv, the caller's own vector.  Transcribing the copy as if it mattered
 // invents a truncation at 15 arguments that the shipped code does not have."  Three bytes refute it:
 //
 //     0x00479cb2   mov  DWORD PTR [ebp-0x40],eax        <- argv[0] is written at ebp-0x40
 //     0x00479cba   lea  eax,[ebp-0x3c]                  <- the copy destination is ebp-0x3c
 //     0x00479cd3   lea  ecx,[ebp-0x40]                  <- execute is handed ebp-0x40
 //
 // ebp-0x40 and ebp-0x3c are the first two slots of ONE array and that array is what execute gets.
 // `ebx` -- the caller's vector -- is the copy's SOURCE, not its destination, and is never passed
 // anywhere.  Transcribing the loop as dead would hand the console an array holding one pointer and
 // twelve words of uninitialised frame whenever argc > 1, which is EVERY observed call site.
 //
 // THE ARRAY IS SIXTEEN SLOTS, not fifteen: `add esp,0xffffffc0` reserves 0x40 bytes at ebp-0x40.
 // That is exactly SimTrigger::callScript's `const char *argv[16]` in
 // common/Sim/Code/simTrigger.cpp:144 -- a second source, sharing no basis with the disassembly,
 // agreeing on the size and on the whole shape of the routine.
 //
 // AND THERE IS NO BOUND CHECK.  The shipped loop compares only against argc, so argc > 16 walks off
 // the frame.  A clamp is added below and marked, because reproducing a stack smash is not
 // transcription.  NO CALL SITE CAN REACH IT: all 29 sites in the image push a literal argc, and the
 // histogram is 8 x 2, 14 x 3, 6 x 4, 1 x 5 (the 5 is notifyArtilleryFired, 0x0047af33).  The
 // clamp is therefore unobservable, which is the only reason it is acceptable.
 //
 // It is tested BEFORE fnResolve, so a client does not even rebuild its name table here.
 //
 // WHAT TRIBES' ENGINE HAS AND THE SHIPPED CODE DOES NOT: SimTrigger::callScript tests
 // `netFlags.test(SimNetObject::Ghostable)` between the server guard and fnResolve and returns NULL
 // for a ghost.  There is no such test in the 109 bytes.  Noted so the reference is not copied in.
 //
 // 2026-10-06 (PS22): REWRITTEN AS THE SHIPPED BODY, byte-exact (tools: BUILD_TU_OUT compile vs the
 // image, fixups masked).  It is SimTrigger::callScript without the Ghostable test: the manager's
 // own isServer() (0x0058f1f8 on [obj+0x44]), va_start taken before fnResolve (0x00479c9b), the
 // sixteen-slot argv, and Console->execute( argc, argv ) with its default privilege 0 (the `push 0`).
 // The resolver now invokes the recovered native lookup for all thirteen script names.
 //@WRITTEN 0x00479c7c ssCallVehicleScript
 const char * __cdecl ssCallVehicleScript( void *obj, Int32 argc, char **fn, ... )
 {
    if( !( (SimObject *) obj )->getManager()->isServer() )    // 0x00479c8b..0x00479c95
       return 0;                                              // 0x00479c97
 
    const char *argv[ 16 ];                                   // [ebp-0x40]
    va_list     args;
    va_start( args, fn );                                     // 0x00479c9b
 
    ( (Vehicle *) obj )->resolveScriptNames();                // 0x00479ca0
    if( !*fn )                                                // 0x00479caa
       return 0;                                              // 0x00479cae
 
    argv[ 0 ] = *fn;                                          // 0x00479cb2
    for( int i = 1; i < argc; i++ )                           // 0x00479cbd..0x00479ccf
       argv[ i ] = va_arg( args, const char * );              // 0x00479cc4
    va_end( args );
    return Console->execute( argc, argv );                    // 0x00479cd1..0x00479cdd
 }
 
-#define SS_STAT_ROUND1( x ) ( (long double) (Int32) ( ( ( x ) + 0.05f ) * 10.0f ) * 0.1L )
+// A stat rounded to one decimal.  The quotient is a float: the left side of a comparison of two of them is spilled across
+// the right side's __ftol as 4 bytes, between the two truncations' ints ([ebp-4], [ebp-8], [ebp-0xc]).
+#define SS_STAT_ROUND1( x ) ( (Int32) ( ( ( x ) + 0.05f ) * 10.0f ) / 10.0f )
 
 // 0x00479cec, 456 B, `ret 0xc`: does the vehicle's loadout pass the server's three stat caps?  Each cap is skipped when zero;
 // the definition's own mass capacity ([findVehicleDefinition( [v+0x200] )+0x5c], NOT null-tested) is tested on EVERY call, between
 // the tech level and the mass cap.  Every comparison is between the two values rounded to one decimal.
-// OPEN (also ssVehicleStatsFitCaps, WarningTag, AddWarningTag): all differ only in stack slots.  The original has three: [ebp-4] int, [ebp-8]
-// float `have`, [ebp-0xc] int, one `have` slot shared by every block, and `fcomp [have]` with the cap side left on the FPU.  Ours puts
-// `have` first and reuses one int slot.  Tried: function-level and block-level have, const or not, have declared after the call, no have
-// (`a < b` and `b > a`: slot order then right, but the spill is a TBYTE, 4 bytes more), `(float)` casts, an inline helper (float or
-// long double, param order both ways, a local in it), named int temps, the macro as inline. --probe run.  2026-11-24 (FitCaps):
-// float inline taking the Int32 truncation, with and without `have`, both comparison orders; `Int32 v; float have; Int32 c;`
-// declared in the slot order: none moves a slot (51-80 of 86).
-// Also tried (AddWarningTag): inline bool over( float have, const float &cap ) (Borland substitutes inline parameters lazily, so
-// the cap side is then evaluated first), inline float round( float ) with an Int32 local, inline tenths( Int32 ) taking the
-// truncation as its parameter, (float) casts on either side (the cast is dropped and the spill is a TBYTE): none better.
-// 2026-11-24 (FitCaps): a float-returning inline (with and without an Int32 local, 0.1L / 0.1 / / 10.0f) used both with `have`
-// and as `round( vehicle side ) > round( cap )` with no local: the plain inline is unchanged, the one with a local is 296 bytes.
-// OPEN (pass 2, opus): class 4 (135/136 layout: frame only, `add esp,-0xc` and the slots).  Tried on the first block:
-// `if( ( have = ROUND( techLevel ) ) > ROUND( capTech ) )` and `if( ROUND( capTech ) < ( have = ROUND( techLevel ) ) )`
-// (both 125 layout, 464 bytes: the cap side is evaluated first and spilled as a TBYTE).  No Tribes text for the rounding.
-// OPEN (pass 3, opus): 122/136, layout 136/136, with the definition's mass as its own `const float limit` (as in
-// ssVehicleStatsWarningTag; chain g split any one of the four).  Left: slots: the original int [ebp-4], have [ebp-8], int
-// [ebp-0xc]; ours have [ebp-4], limit [ebp-8], both ints [ebp-0xc].  Splitting two or more blocks: 113.
-// OPEN (frame, 2026-12-02; all four): read with the frame allocator (reference/BCC32-ALLOCATOR.md, "The frame (stack slots)":
-// memory variables are homed in declaration order from [ebp-4], the int stored for `fild` is an expression temporary below
-// every home and reused by every statement).  So the original's [ebp-4] is a function-level Int32 that lives in memory,
-// declared before ONE function-level `float have` ([ebp-8], the limit block's too), and [ebp-0xc] is the cap side's
-// temporary.  Locator: `volatile Int32 n; float have;` with `n = ( x + 0.05f ) * 10.0f; have = n * 0.1L;` in each block
-// gives MATCH in all four (136, 86, 140, 88); not kept (volatile).  Without it n takes EAX (72/86).  No natural form found
-// that keeps an Int32 in memory with no code: it needs its address taken, an asm mention or an aggregate.
-// OPEN (pass 4, opus; all four): an aggregate is not it.  On FitCaps (80/86): `Int32 n;` with `(void) &n;` MATCH (an
-// address-taken scalar); `struct { Int32 v; } n;` 62, a union 62, `Int32 n[ 1 ];` 62, a local struct with an inline set() 57
-// or get() 62, `div_t` (quot) 53, `Point2I` (x) 53, `BitSet32` 60.  An aggregate member's value is copy-propagated (`mov
-// [n],esi; mov [t],esi; fild [t]`) where the original does `fild [ebp-4]` from the variable.  No signed 4-byte class with
-// conversions exists here or in darkstar.  Left: what takes n's address with no code.
-// OPEN (pass 6, opus): (D), the address, proved on ssVehicleStatsFitCaps (`--rewrite -n` MATCH, no ranking does); see there.
 //@WRITTEN 0x00479cec updateVehicleStatValue
 bool updateVehicleStatValue( Vehicle *vehicle, float capTech, float capMass, float capCombat )
 {
-   float have;
    m_fpuSetControlState( 0x0f7f );                                          // 0x00479cf5..0x00479cff
    if( capTech != 0.0f )                                                     // 0x00479d00
    {
-      have = SS_STAT_ROUND1( vehicle->techLevel );                           // 0x00479d0e..0x00479d33
-      if( SS_STAT_ROUND1( capTech ) < have )                                 // 0x00479d36..0x00479d5e
+      if( SS_STAT_ROUND1( vehicle->techLevel ) > SS_STAT_ROUND1( capTech ) ) // 0x00479d0e..0x00479d5e
... (182 more lines: git diff -W 95ac9713c e32b36b8b -- src/game/code/ssVehicleModule.cpp)
```

## 16. `ssVehicleStatsWarningTag` 0x00479fb8 (src/game/code/ssVehicleModule.cpp, 488 bytes, was DIFF)

2026-12-08 21:52, merge e32b36b8b.
- Merge: the four stat-cap functions and computeBearingToTarget match

```diff
@@ -10532,283 +10532,180 @@ void Vehicle::resolveScriptNames()
 //---------------------------------------------------------------------------------------------
 // E1 -- 0x00479c7c, 109 bytes.
 //
 //     0x00479c8b  mov eax,[edi+0x44] ; call 0x0058f1f8   ; SimManager::isServer
 //     0x00479c95  jne +0x1f ; else xor eax,eax ; ret     ; A CLIENT RUNS NOTHING
 //     0x00479c9b  lea ebx,[ebp+0x14]                     ; &va_arg[0]
 //     0x00479c9e  mov eax,edi ; call 0x00479a98          ; fnResolve
 //     0x00479ca5  mov edx,[ebp+0x10] ; mov eax,[edx]     ; *fn
 //     0x00479caa  test eax,eax ; je -> return 0
 //     0x00479cb2  mov [ebp-0x40],eax                     ; argv[0] = *fn
 //     0x00479cb5  edx=1 ; eax=&[ebp-0x3c]                ; &argv[1]
 //     0x00479cbd  while (argc > edx) { ebx+=4; *eax=[ebx-4]; edx++; eax+=4; }
 //     0x00479cd1  push 0 ; lea ecx,[ebp-0x40] ; edx=argc ; eax=ds:0x00712b34 ; call 0x005e3678
 //
 // The entry's trap reads: "THE COPY LOOP IS DEAD.  It fills a local array that execute() is never
 // passed -- execute gets &argv, the caller's own vector.  Transcribing the copy as if it mattered
 // invents a truncation at 15 arguments that the shipped code does not have."  Three bytes refute it:
 //
 //     0x00479cb2   mov  DWORD PTR [ebp-0x40],eax        <- argv[0] is written at ebp-0x40
 //     0x00479cba   lea  eax,[ebp-0x3c]                  <- the copy destination is ebp-0x3c
 //     0x00479cd3   lea  ecx,[ebp-0x40]                  <- execute is handed ebp-0x40
 //
 // ebp-0x40 and ebp-0x3c are the first two slots of ONE array and that array is what execute gets.
 // `ebx` -- the caller's vector -- is the copy's SOURCE, not its destination, and is never passed
 // anywhere.  Transcribing the loop as dead would hand the console an array holding one pointer and
 // twelve words of uninitialised frame whenever argc > 1, which is EVERY observed call site.
 //
 // THE ARRAY IS SIXTEEN SLOTS, not fifteen: `add esp,0xffffffc0` reserves 0x40 bytes at ebp-0x40.
 // That is exactly SimTrigger::callScript's `const char *argv[16]` in
 // common/Sim/Code/simTrigger.cpp:144 -- a second source, sharing no basis with the disassembly,
 // agreeing on the size and on the whole shape of the routine.
 //
 // AND THERE IS NO BOUND CHECK.  The shipped loop compares only against argc, so argc > 16 walks off
 // the frame.  A clamp is added below and marked, because reproducing a stack smash is not
 // transcription.  NO CALL SITE CAN REACH IT: all 29 sites in the image push a literal argc, and the
 // histogram is 8 x 2, 14 x 3, 6 x 4, 1 x 5 (the 5 is notifyArtilleryFired, 0x0047af33).  The
 // clamp is therefore unobservable, which is the only reason it is acceptable.
 //
 // It is tested BEFORE fnResolve, so a client does not even rebuild its name table here.
 //
 // WHAT TRIBES' ENGINE HAS AND THE SHIPPED CODE DOES NOT: SimTrigger::callScript tests
 // `netFlags.test(SimNetObject::Ghostable)` between the server guard and fnResolve and returns NULL
 // for a ghost.  There is no such test in the 109 bytes.  Noted so the reference is not copied in.
 //
 // 2026-10-06 (PS22): REWRITTEN AS THE SHIPPED BODY, byte-exact (tools: BUILD_TU_OUT compile vs the
 // image, fixups masked).  It is SimTrigger::callScript without the Ghostable test: the manager's
 // own isServer() (0x0058f1f8 on [obj+0x44]), va_start taken before fnResolve (0x00479c9b), the
 // sixteen-slot argv, and Console->execute( argc, argv ) with its default privilege 0 (the `push 0`).
 // The resolver now invokes the recovered native lookup for all thirteen script names.
 //@WRITTEN 0x00479c7c ssCallVehicleScript
 const char * __cdecl ssCallVehicleScript( void *obj, Int32 argc, char **fn, ... )
 {
    if( !( (SimObject *) obj )->getManager()->isServer() )    // 0x00479c8b..0x00479c95
       return 0;                                              // 0x00479c97
 
    const char *argv[ 16 ];                                   // [ebp-0x40]
    va_list     args;
    va_start( args, fn );                                     // 0x00479c9b
 
    ( (Vehicle *) obj )->resolveScriptNames();                // 0x00479ca0
    if( !*fn )                                                // 0x00479caa
       return 0;                                              // 0x00479cae
 
    argv[ 0 ] = *fn;                                          // 0x00479cb2
    for( int i = 1; i < argc; i++ )                           // 0x00479cbd..0x00479ccf
       argv[ i ] = va_arg( args, const char * );              // 0x00479cc4
    va_end( args );
    return Console->execute( argc, argv );                    // 0x00479cd1..0x00479cdd
 }
 
-#define SS_STAT_ROUND1( x ) ( (long double) (Int32) ( ( ( x ) + 0.05f ) * 10.0f ) * 0.1L )
+// A stat rounded to one decimal.  The quotient is a float: the left side of a comparison of two of them is spilled across
+// the right side's __ftol as 4 bytes, between the two truncations' ints ([ebp-4], [ebp-8], [ebp-0xc]).
+#define SS_STAT_ROUND1( x ) ( (Int32) ( ( ( x ) + 0.05f ) * 10.0f ) / 10.0f )
 
 // 0x00479cec, 456 B, `ret 0xc`: does the vehicle's loadout pass the server's three stat caps?  Each cap is skipped when zero;
 // the definition's own mass capacity ([findVehicleDefinition( [v+0x200] )+0x5c], NOT null-tested) is tested on EVERY call, between
 // the tech level and the mass cap.  Every comparison is between the two values rounded to one decimal.
-// OPEN (also ssVehicleStatsFitCaps, WarningTag, AddWarningTag): all differ only in stack slots.  The original has three: [ebp-4] int, [ebp-8]
-// float `have`, [ebp-0xc] int, one `have` slot shared by every block, and `fcomp [have]` with the cap side left on the FPU.  Ours puts
-// `have` first and reuses one int slot.  Tried: function-level and block-level have, const or not, have declared after the call, no have
-// (`a < b` and `b > a`: slot order then right, but the spill is a TBYTE, 4 bytes more), `(float)` casts, an inline helper (float or
-// long double, param order both ways, a local in it), named int temps, the macro as inline. --probe run.  2026-11-24 (FitCaps):
-// float inline taking the Int32 truncation, with and without `have`, both comparison orders; `Int32 v; float have; Int32 c;`
-// declared in the slot order: none moves a slot (51-80 of 86).
-// Also tried (AddWarningTag): inline bool over( float have, const float &cap ) (Borland substitutes inline parameters lazily, so
-// the cap side is then evaluated first), inline float round( float ) with an Int32 local, inline tenths( Int32 ) taking the
-// truncation as its parameter, (float) casts on either side (the cast is dropped and the spill is a TBYTE): none better.
-// 2026-11-24 (FitCaps): a float-returning inline (with and without an Int32 local, 0.1L / 0.1 / / 10.0f) used both with `have`
-// and as `round( vehicle side ) > round( cap )` with no local: the plain inline is unchanged, the one with a local is 296 bytes.
-// OPEN (pass 2, opus): class 4 (135/136 layout: frame only, `add esp,-0xc` and the slots).  Tried on the first block:
-// `if( ( have = ROUND( techLevel ) ) > ROUND( capTech ) )` and `if( ROUND( capTech ) < ( have = ROUND( techLevel ) ) )`
-// (both 125 layout, 464 bytes: the cap side is evaluated first and spilled as a TBYTE).  No Tribes text for the rounding.
-// OPEN (pass 3, opus): 122/136, layout 136/136, with the definition's mass as its own `const float limit` (as in
-// ssVehicleStatsWarningTag; chain g split any one of the four).  Left: slots: the original int [ebp-4], have [ebp-8], int
-// [ebp-0xc]; ours have [ebp-4], limit [ebp-8], both ints [ebp-0xc].  Splitting two or more blocks: 113.
-// OPEN (frame, 2026-12-02; all four): read with the frame allocator (reference/BCC32-ALLOCATOR.md, "The frame (stack slots)":
-// memory variables are homed in declaration order from [ebp-4], the int stored for `fild` is an expression temporary below
-// every home and reused by every statement).  So the original's [ebp-4] is a function-level Int32 that lives in memory,
-// declared before ONE function-level `float have` ([ebp-8], the limit block's too), and [ebp-0xc] is the cap side's
-// temporary.  Locator: `volatile Int32 n; float have;` with `n = ( x + 0.05f ) * 10.0f; have = n * 0.1L;` in each block
-// gives MATCH in all four (136, 86, 140, 88); not kept (volatile).  Without it n takes EAX (72/86).  No natural form found
-// that keeps an Int32 in memory with no code: it needs its address taken, an asm mention or an aggregate.
-// OPEN (pass 4, opus; all four): an aggregate is not it.  On FitCaps (80/86): `Int32 n;` with `(void) &n;` MATCH (an
-// address-taken scalar); `struct { Int32 v; } n;` 62, a union 62, `Int32 n[ 1 ];` 62, a local struct with an inline set() 57
-// or get() 62, `div_t` (quot) 53, `Point2I` (x) 53, `BitSet32` 60.  An aggregate member's value is copy-propagated (`mov
-// [n],esi; mov [t],esi; fild [t]`) where the original does `fild [ebp-4]` from the variable.  No signed 4-byte class with
-// conversions exists here or in darkstar.  Left: what takes n's address with no code.
-// OPEN (pass 6, opus): (D), the address, proved on ssVehicleStatsFitCaps (`--rewrite -n` MATCH, no ranking does); see there.
 //@WRITTEN 0x00479cec updateVehicleStatValue
 bool updateVehicleStatValue( Vehicle *vehicle, float capTech, float capMass, float capCombat )
 {
-   float have;
    m_fpuSetControlState( 0x0f7f );                                          // 0x00479cf5..0x00479cff
    if( capTech != 0.0f )                                                     // 0x00479d00
    {
-      have = SS_STAT_ROUND1( vehicle->techLevel );                           // 0x00479d0e..0x00479d33
-      if( SS_STAT_ROUND1( capTech ) < have )                                 // 0x00479d36..0x00479d5e
+      if( SS_STAT_ROUND1( vehicle->techLevel ) > SS_STAT_ROUND1( capTech ) ) // 0x00479d0e..0x00479d5e
... (182 more lines: git diff -W 95ac9713c e32b36b8b -- src/game/code/ssVehicleModule.cpp)
```

## 17. `ssVehicleStatsAddWarningTag` 0x0047a1a0 (src/game/code/ssVehicleModule.cpp, 276 bytes, was DIFF)

2026-12-08 21:52, merge e32b36b8b.
- Merge: the four stat-cap functions and computeBearingToTarget match

```diff
@@ -10532,283 +10532,180 @@ void Vehicle::resolveScriptNames()
 //---------------------------------------------------------------------------------------------
 // E1 -- 0x00479c7c, 109 bytes.
 //
 //     0x00479c8b  mov eax,[edi+0x44] ; call 0x0058f1f8   ; SimManager::isServer
 //     0x00479c95  jne +0x1f ; else xor eax,eax ; ret     ; A CLIENT RUNS NOTHING
 //     0x00479c9b  lea ebx,[ebp+0x14]                     ; &va_arg[0]
 //     0x00479c9e  mov eax,edi ; call 0x00479a98          ; fnResolve
 //     0x00479ca5  mov edx,[ebp+0x10] ; mov eax,[edx]     ; *fn
 //     0x00479caa  test eax,eax ; je -> return 0
 //     0x00479cb2  mov [ebp-0x40],eax                     ; argv[0] = *fn
 //     0x00479cb5  edx=1 ; eax=&[ebp-0x3c]                ; &argv[1]
 //     0x00479cbd  while (argc > edx) { ebx+=4; *eax=[ebx-4]; edx++; eax+=4; }
 //     0x00479cd1  push 0 ; lea ecx,[ebp-0x40] ; edx=argc ; eax=ds:0x00712b34 ; call 0x005e3678
 //
 // The entry's trap reads: "THE COPY LOOP IS DEAD.  It fills a local array that execute() is never
 // passed -- execute gets &argv, the caller's own vector.  Transcribing the copy as if it mattered
 // invents a truncation at 15 arguments that the shipped code does not have."  Three bytes refute it:
 //
 //     0x00479cb2   mov  DWORD PTR [ebp-0x40],eax        <- argv[0] is written at ebp-0x40
 //     0x00479cba   lea  eax,[ebp-0x3c]                  <- the copy destination is ebp-0x3c
 //     0x00479cd3   lea  ecx,[ebp-0x40]                  <- execute is handed ebp-0x40
 //
 // ebp-0x40 and ebp-0x3c are the first two slots of ONE array and that array is what execute gets.
 // `ebx` -- the caller's vector -- is the copy's SOURCE, not its destination, and is never passed
 // anywhere.  Transcribing the loop as dead would hand the console an array holding one pointer and
 // twelve words of uninitialised frame whenever argc > 1, which is EVERY observed call site.
 //
 // THE ARRAY IS SIXTEEN SLOTS, not fifteen: `add esp,0xffffffc0` reserves 0x40 bytes at ebp-0x40.
 // That is exactly SimTrigger::callScript's `const char *argv[16]` in
 // common/Sim/Code/simTrigger.cpp:144 -- a second source, sharing no basis with the disassembly,
 // agreeing on the size and on the whole shape of the routine.
 //
 // AND THERE IS NO BOUND CHECK.  The shipped loop compares only against argc, so argc > 16 walks off
 // the frame.  A clamp is added below and marked, because reproducing a stack smash is not
 // transcription.  NO CALL SITE CAN REACH IT: all 29 sites in the image push a literal argc, and the
 // histogram is 8 x 2, 14 x 3, 6 x 4, 1 x 5 (the 5 is notifyArtilleryFired, 0x0047af33).  The
 // clamp is therefore unobservable, which is the only reason it is acceptable.
 //
 // It is tested BEFORE fnResolve, so a client does not even rebuild its name table here.
 //
 // WHAT TRIBES' ENGINE HAS AND THE SHIPPED CODE DOES NOT: SimTrigger::callScript tests
 // `netFlags.test(SimNetObject::Ghostable)` between the server guard and fnResolve and returns NULL
 // for a ghost.  There is no such test in the 109 bytes.  Noted so the reference is not copied in.
 //
 // 2026-10-06 (PS22): REWRITTEN AS THE SHIPPED BODY, byte-exact (tools: BUILD_TU_OUT compile vs the
 // image, fixups masked).  It is SimTrigger::callScript without the Ghostable test: the manager's
 // own isServer() (0x0058f1f8 on [obj+0x44]), va_start taken before fnResolve (0x00479c9b), the
 // sixteen-slot argv, and Console->execute( argc, argv ) with its default privilege 0 (the `push 0`).
 // The resolver now invokes the recovered native lookup for all thirteen script names.
 //@WRITTEN 0x00479c7c ssCallVehicleScript
 const char * __cdecl ssCallVehicleScript( void *obj, Int32 argc, char **fn, ... )
 {
    if( !( (SimObject *) obj )->getManager()->isServer() )    // 0x00479c8b..0x00479c95
       return 0;                                              // 0x00479c97
 
    const char *argv[ 16 ];                                   // [ebp-0x40]
    va_list     args;
    va_start( args, fn );                                     // 0x00479c9b
 
    ( (Vehicle *) obj )->resolveScriptNames();                // 0x00479ca0
    if( !*fn )                                                // 0x00479caa
       return 0;                                              // 0x00479cae
 
    argv[ 0 ] = *fn;                                          // 0x00479cb2
    for( int i = 1; i < argc; i++ )                           // 0x00479cbd..0x00479ccf
       argv[ i ] = va_arg( args, const char * );              // 0x00479cc4
    va_end( args );
    return Console->execute( argc, argv );                    // 0x00479cd1..0x00479cdd
 }
 
-#define SS_STAT_ROUND1( x ) ( (long double) (Int32) ( ( ( x ) + 0.05f ) * 10.0f ) * 0.1L )
+// A stat rounded to one decimal.  The quotient is a float: the left side of a comparison of two of them is spilled across
+// the right side's __ftol as 4 bytes, between the two truncations' ints ([ebp-4], [ebp-8], [ebp-0xc]).
+#define SS_STAT_ROUND1( x ) ( (Int32) ( ( ( x ) + 0.05f ) * 10.0f ) / 10.0f )
 
 // 0x00479cec, 456 B, `ret 0xc`: does the vehicle's loadout pass the server's three stat caps?  Each cap is skipped when zero;
 // the definition's own mass capacity ([findVehicleDefinition( [v+0x200] )+0x5c], NOT null-tested) is tested on EVERY call, between
 // the tech level and the mass cap.  Every comparison is between the two values rounded to one decimal.
-// OPEN (also ssVehicleStatsFitCaps, WarningTag, AddWarningTag): all differ only in stack slots.  The original has three: [ebp-4] int, [ebp-8]
-// float `have`, [ebp-0xc] int, one `have` slot shared by every block, and `fcomp [have]` with the cap side left on the FPU.  Ours puts
-// `have` first and reuses one int slot.  Tried: function-level and block-level have, const or not, have declared after the call, no have
-// (`a < b` and `b > a`: slot order then right, but the spill is a TBYTE, 4 bytes more), `(float)` casts, an inline helper (float or
-// long double, param order both ways, a local in it), named int temps, the macro as inline. --probe run.  2026-11-24 (FitCaps):
-// float inline taking the Int32 truncation, with and without `have`, both comparison orders; `Int32 v; float have; Int32 c;`
-// declared in the slot order: none moves a slot (51-80 of 86).
-// Also tried (AddWarningTag): inline bool over( float have, const float &cap ) (Borland substitutes inline parameters lazily, so
-// the cap side is then evaluated first), inline float round( float ) with an Int32 local, inline tenths( Int32 ) taking the
-// truncation as its parameter, (float) casts on either side (the cast is dropped and the spill is a TBYTE): none better.
-// 2026-11-24 (FitCaps): a float-returning inline (with and without an Int32 local, 0.1L / 0.1 / / 10.0f) used both with `have`
-// and as `round( vehicle side ) > round( cap )` with no local: the plain inline is unchanged, the one with a local is 296 bytes.
-// OPEN (pass 2, opus): class 4 (135/136 layout: frame only, `add esp,-0xc` and the slots).  Tried on the first block:
-// `if( ( have = ROUND( techLevel ) ) > ROUND( capTech ) )` and `if( ROUND( capTech ) < ( have = ROUND( techLevel ) ) )`
-// (both 125 layout, 464 bytes: the cap side is evaluated first and spilled as a TBYTE).  No Tribes text for the rounding.
-// OPEN (pass 3, opus): 122/136, layout 136/136, with the definition's mass as its own `const float limit` (as in
-// ssVehicleStatsWarningTag; chain g split any one of the four).  Left: slots: the original int [ebp-4], have [ebp-8], int
-// [ebp-0xc]; ours have [ebp-4], limit [ebp-8], both ints [ebp-0xc].  Splitting two or more blocks: 113.
-// OPEN (frame, 2026-12-02; all four): read with the frame allocator (reference/BCC32-ALLOCATOR.md, "The frame (stack slots)":
-// memory variables are homed in declaration order from [ebp-4], the int stored for `fild` is an expression temporary below
-// every home and reused by every statement).  So the original's [ebp-4] is a function-level Int32 that lives in memory,
-// declared before ONE function-level `float have` ([ebp-8], the limit block's too), and [ebp-0xc] is the cap side's
-// temporary.  Locator: `volatile Int32 n; float have;` with `n = ( x + 0.05f ) * 10.0f; have = n * 0.1L;` in each block
-// gives MATCH in all four (136, 86, 140, 88); not kept (volatile).  Without it n takes EAX (72/86).  No natural form found
-// that keeps an Int32 in memory with no code: it needs its address taken, an asm mention or an aggregate.
-// OPEN (pass 4, opus; all four): an aggregate is not it.  On FitCaps (80/86): `Int32 n;` with `(void) &n;` MATCH (an
-// address-taken scalar); `struct { Int32 v; } n;` 62, a union 62, `Int32 n[ 1 ];` 62, a local struct with an inline set() 57
-// or get() 62, `div_t` (quot) 53, `Point2I` (x) 53, `BitSet32` 60.  An aggregate member's value is copy-propagated (`mov
-// [n],esi; mov [t],esi; fild [t]`) where the original does `fild [ebp-4]` from the variable.  No signed 4-byte class with
-// conversions exists here or in darkstar.  Left: what takes n's address with no code.
-// OPEN (pass 6, opus): (D), the address, proved on ssVehicleStatsFitCaps (`--rewrite -n` MATCH, no ranking does); see there.
 //@WRITTEN 0x00479cec updateVehicleStatValue
 bool updateVehicleStatValue( Vehicle *vehicle, float capTech, float capMass, float capCombat )
 {
-   float have;
    m_fpuSetControlState( 0x0f7f );                                          // 0x00479cf5..0x00479cff
    if( capTech != 0.0f )                                                     // 0x00479d00
    {
-      have = SS_STAT_ROUND1( vehicle->techLevel );                           // 0x00479d0e..0x00479d33
-      if( SS_STAT_ROUND1( capTech ) < have )                                 // 0x00479d36..0x00479d5e
+      if( SS_STAT_ROUND1( vehicle->techLevel ) > SS_STAT_ROUND1( capTech ) ) // 0x00479d0e..0x00479d5e
... (182 more lines: git diff -W 95ac9713c e32b36b8b -- src/game/code/ssVehicleModule.cpp)
```

## 18. `ESCSDelegate::simConnect` 0x0045f4d0 (src/game/code/ssShippedCSDelegate.cpp, 885 bytes, was DIFF)

2026-12-08 19:23, merge 95ac9713c.
- ESCSDelegate::simConnect: MATCH, one byte local for the three table sizes

```diff
@@ -716,121 +716,85 @@ void ESCSDelegate::overrideNetPrefsForLoopback()
 // 0x0045f488, 72 bytes.
 //@WRITTEN 0x0045f488 restoreNetPrefs
 void ESCSDelegate::restoreNetPrefs()
 {
    if(mNetPrefsOverridden)
    {
       mNetPrefsOverridden = false;
       Console->setIntVariable("pref::PacketRate", mSavedPacketRate);
       if(!gCampaignRoster.saveGameLoaded)
          Console->setIntVariable("pref::PacketSize", mSavedPacketSize);
    }
 }
 
 //@WRITTEN 0x0045f4d0 updateObject
-// The canvas is the direct `static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) )` of the eight matched siblings
-// (the raw `SimObject *simCanvas` local that stood here was a stand-in, 229 of 239).  With it the original's allocation (ESI
-// transportAddress, EDI vehicle, EBP size) needs transportAddress to weigh FIVE mentions; the text has three (strcmp, connect,
-// strcpy), and with three or four it gets its home slot, vehicle ESI, size EDI and EBP stays shut (144 of 239, 891 bytes).
-// `ssm live` shows no other candidate involved, and one mention more is not enough: it takes two, anywhere (top, after the
-// loopback test, in the return arm: any two of three positions match).  The two `(void) transportAddress;` below stand for
-// them.  AGENTS.md checklist: (a) `bool connected = connect( .. ); if( connected )`, `return connected;`, `if( !connect( .. ) )
-// return false;`, `bool loopback = !strcmp( .. )`: none (144 or worse); (b) not an object; (c) no cached copy to re-read: a
-// `len`, `vehicleName`, `team` or `autoDrop` local elsewhere changes nothing, so it is this parameter's weight and not the
-// candidate count; (d) not assigned; (e) `const char *` is the type; (f) the likely truth: two one-line inlines over the
-// address (the loopback test and the remembered-address copy) would each add one mention (an argument copied into an inline's
-// parameter counts for the argument); none exists in the headers or in this unit's matched functions ("LOOPBACK" and
-// mConnectAddress are used nowhere else in that shape), so none was invented; (g) the positions are free, see above.
-// OPEN (pass 1, opus): 144/203 of 239 without the stand-ins.  ssm alloc: transportAddress 2.50 (strcmp 1, connect 1, the
-// strcpy in the success arm 0.5) below <temp> 4 and vehicle 3.26, so it gets its home slot; the original's ESI needs it
-// above both (about 4.5: two full mentions more).  Tried: `if( !connect( .. ) ) return false; strcpy( .. ); return true;`
-// 195; `writeFlag( vehicle )` for `vehicle != NULL` (no change); the canvas assigned in the getTag test 205 (889 bytes, the
-// frame moves; not kept); with both 197.  Left: two mentions of the address the original has and the bytes do not show.
-// OPEN (1.004, opus): 1.004 0x00460b28 adds one statement before the connect (a global version, when >= 4, written as a 4-byte value through the stream's virtual write): its by-value Int32 is homed at [esp+4], after the three byte homes and before buf, so every aggregate moves 4; transportAddress ESI, vehicle EDI, size EBP as in the target: the new statement does not mention the address, so no evidence for its two missing mentions.
-// OPEN (pass 2, opus): 144/239 (203).  --flow: the same computation up to the frame (81 stack-offset pairs); --frame:
-// ours homes transportAddress at [esp] (the original keeps it in ESI), so every aggregate sits 4 bytes on.  Tribes'
-// FearCSDelegate::simConnect / MainCSDelegate::simConnect mention the address once (the connect): no help.  Not reworked.
-// OPEN (pass 3, opus): 144/239 (203).  --frame: the only difference is transportAddress's home at [esp] (an evicted
-// candidate, #5 of 25); the original keeps it in ESI and pushes EBP.  Tried: a file-static `isLoopbackAddress( address )`
-// inline for the strcmp (145/203, 901 B: an inline's copy does not add the weight), `bool connected = connect( .. ); if(
-// connected ) strcpy( .. ); return connected;` (195), both (195).
-// OPEN (pass 4, opus): 144/239 (203).  `alloc --ranges`: the rival is c16 `<temp>` (4 uses, line 817: the canvas cast's null-check
-// temporary), ranked #2 and coloured among the first three (ESI); transportAddress (2.50) conflicts with it and is evicted.  The
-// original needs transportAddress in the first three: 4.0 uses (a tie with <temp>, made first) or more, i.e. +1.5; or (`--solve`,
-// MATCH) bstream ranked above <temp> (+1.37 priority = +5.5 uses of an aggregate: not plausible).  Tried this pass: `if( !connect(
-// .. ) ) return false; strcpy; return true;` 195, `strcmp( transportAddress, "LOOPBACK" ) == 0` 202, `else return false;` and `else
-// if( !strcmp .. )` (no change), every combination; `--shapes --climb --beam 3` (46 variants): nothing.
-// OPEN (pass 5, opus): 144/239 (203).  `alloc --against`: the first three are var (9, EAX), this (6.01, EBX) and the canvas
-// cast's <temp> (4, ESI); the original's <temp> is EDI (after vehicle), so transportAddress (2.50) is one of its first three.
-// `alloc --source --target 'transportAddress>@2'`: no weight-only rewrite of lines 795-858 moves it (the model: 3.51 uses
-// short).  The original's LOOPBACK test is the inline strcmp (`mov eax,"LOOPBACK"; mov edx,esi; mov cl,[eax]; cmp cl,[edx]`),
-// the same as ours.  Tried: `DNet::VC *vc = connect( .. ); if( vc )`, `connect( .. ) != NULL`, `dynamic_cast` for the canvas
-// (909 B), `SimGui::Canvas *canvas; canvas = static_cast<..>( .. );`: no change; the raw `SimObject *obj` before the cast
-// 229/235 at 881 B is the locator lessons/registers.md already rules out.
+// The canvas is the direct `static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) )` of the eight matched siblings.
+// The three table sizes go out through ONE byte local: its six uses rank it third, above the canvas cast's temporary, which
+// would otherwise take ESI among the first three and leave transportAddress its home slot.
 bool ESCSDelegate::simConnect(const char *transportAddress)
 {
    if(isServer)
       return false;
 
    if(!strcmp("LOOPBACK", transportAddress))
       overrideNetPrefsForLoopback();
-   // OPEN (stand-in removed 2026-12-02): `(void) transportAddress;` stood here and gave MATCH: a locator (one more counted use of transportAddress), not source.  Its note: see the note above the function
 
    char buf[23];
    buf[22] = 0;
    BYTE buffer[DNet::MaxPacketSize];
    BitStream bstream(buffer, DNet::MaxPacketSize);
 
    bstream.write(4, ssGameTag);
    bstream.writeString(ssGameVersion);
 
    const char *var = Console->getVariable("$client::Password");
    strncpy(buf, var ? var : "", 22);
    bstream.writeString(buf);
 
    Vehicle *vehicle = loadVehicleDefinition(Console->getVariable("$client::Vehicle"), manager);
    if(bstream.writeFlag(vehicle != NULL))
    {
       BYTE vbuf[256];
       MemRWStream vstream(256, vbuf);
       vehicle->store(vstream, 0);
       int size = vstream.getPosition();
       bstream.writeInt(size, 8);
       bstream.write(size, vbuf);
       delete vehicle;
    }
 
-   BYTE numVehicles = gSsVehicleDefinitions.size();
-   bstream.write(numVehicles);
-   bstream.write(BYTE(gSsWeaponTypes.size()));
-   bstream.write(BYTE(g_ssComponentEntries.size()));
+   BYTE count = gSsVehicleDefinitions.size();
+   bstream.write(count);
+   count = gSsWeaponTypes.size();
+   bstream.write(count);
+   count = g_ssComponentEntries.size();
+   bstream.write(count);
 
    var = Console->getVariable("$client::Name");
    strncpy(buf, var ? var : "no name", 22);
    bstream.writeString(buf);
 
    var = Console->getVariable("$client::SquadName");
    strncpy(buf, var ? var : "no name", 22);
    bstream.writeString(buf);
 
    bstream.write(BYTE(Console->getIntVariable("$client::Team", 0)));
    bstream.writeFlag(Console->getBoolVariable("$client::autoDrop", true));
 
    SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
    if(canvas->getContentControl()->getTag() != IDBMP_LOADING)
    {
       canvas->onMessage(0, IDGUI_LOADING);
       forceRenderSingleFrame();
    }
 
    if(connect(transportAddress, buffer, bstream.getBytePtr() - buffer))
... (11 more lines: git diff -W 09bd63053 95ac9713c -- src/game/code/ssShippedCSDelegate.cpp)
```

## 19. `SimGui::GuiPilotSummaryCtrl::load` 0x004dbd40 (src/game/code/ssPilotSummary.cpp, 2241 bytes, was DIFF)

2026-12-08 19:23, merge 95ac9713c.
- GuiPilotSummaryCtrl::load: MATCH, the bio control through its own TextFormat pointer

```diff
@@ -95,193 +95,136 @@ GuiPilotSummaryCtrl::GuiPilotSummaryCtrl()
 // GuiPilotSummaryCtrl::~GuiPilotSummaryCtrl -- 0x004dbd0c: nothing of its own; Control's.
 //@WRITTEN 0x004dbd0c GuiPilotSummaryCtrl::~GuiPilotSummaryCtrl
 GuiPilotSummaryCtrl::~GuiPilotSummaryCtrl()
 {
 }
 
 // GuiPilotSummaryCtrl::load -- 0x004dbd40: shows the roster pilot of that name (nothing changes when the control already shows the name, or no
 // roster pilot has it).  The portrait, name, call sign (only for a pilot of a race other than the one tag 0x1fe2f names), rank, skill and
 // accuracy ratings, kill and mission counts, and the bio text fill the page; each block after the first is moved below the one above.  A missing
 // string shows the text of tag 0x1fdba.  The squad screen's onMessage and the recruit screen are its callers.
-// OPEN: second pass: both resize arguments built in the call (resize( Point2I( x, y ), Point2I( ext.x, getMinYExtent() + 5 ) )) reproduces the
-// OPEN: original's temp layout at that call (the extent's scalars [esp+0x20]/[esp+0x24], the object at [esp+0x34], the position pair copied once) but
-// OPEN: scores 557 (the getMinYExtent inline then keeps numLines in a register, the original in a slot: the frame is 0x18 bigger elsewhere); a named
-// OPEN: Point2I( ... ) local: 536.  Neither kept.
-// OPEN: 507 of 605 (580 by layout).  The original frame is 0x18 bigger.  The birth-date resize passes a Point2I built in the argument list
-// (x stored to a temp before the getMinYExtent inline runs, then copied to a second temp); newExtent as a local, `.set`, member stores and the
-// inline temporary each lower the score.
-// OPEN (pass 2, opus): 506/605, 583 layout (was 507/580): the bio extent as `newExtent = Point2I( .. )` (frame 0xc4, original 0xd0).
-// Tried in a grid with it: the birth-date resize with both Point2I built in the call, `newExtent = Point2I( extent.x, .. )` before the
-// last resize, `ctl->extent = Point2I( 0x12c, 0x10 )` (none above 583); resize( .., Point2I( ctl->extent.x, getHeight() ) ) (581).
-// OPEN (pass 3, opus): --flow's two counts (a phi over the +0x1c8 reads, 2 x against 1) are the second getMinYExtent inline:
-// the original stores `&ctl->+0x1c8` to a slot ([esp+0x3c], then [esp+0x40] for the line pointer) and reloads it for each
-// test, ours keeps it in EDX; the same computation otherwise.  Not reworked this pass.
-// OPEN (pass 4, opus): 519/605 (592), 2244 bytes against 2241: the birth-date block through `TextWrap *wrap` (no casts) and `Point2I newPosition( wrap->position.x, y ); wrap->resize( newPosition, newExtent );` (not named `position`: that shadows the member the last resize passes).  Sweep d's `Control *controlWithTag` plus `Int32 x = controlWithTag->position.x;` gives 595 but 2271 bytes and exact 506: refused (a one-use local).  Left: the birth-date resize's temporaries order and the last setText's pushes scheduled before the ternary.
-// OPEN (pass 5, opus): chain g (the bio block through its own `Control *controlWithTag` instead of `ctl`) 542/605 (598) but
-// 2258 bytes against 2241 (ours 2244): the last resize then builds its arguments through extra slot copies the original
-// lacks; not taken.
-// OPEN (pass 6, opus): the roster walk's pointer is the original's: `for( Int32 i .. ) .. records[ i ]` 577, with a `record` local
-// 576, `p != end()` 591 (all against 592).
-// OPEN (pass 7, opus): 519/605 (592).  `alloc --scratch` #140 (one request more since the getMinYExtent call's `this`): the
-// original builds the resize's position from wrap->position.x and y straight into the argument slots where ours copies the
-// named Point2I.  Tried (grid): `wrap->resize( Point2I( wrap->position.x, y ), newExtent )` (507/590), `newExtent.set( .. )`
-// (505/588), `newExtent.x = ..; newExtent.y = ..;` (495/581), and their combinations (495..506).
-// OPEN (pass 8, opus): 576/605 (599), 2253 bytes against 2241 (was 519/592, 2244).  `--frame` named a 16-byte home after
-// `empty`: the original's [esp+0x10] and [esp+0x18] are the birth-date resize's position Point2I and its copy, built in the
-// call ahead of the extent's temporaries: both arguments now built in the call; the bio's formatControlString takes the
-// defaults (the original pushes 0 then 1).  Left: the bio's `newExtent = Point2I( .. )` builds a temporary and copies it
-// (the 12 bytes we are over) where the original constructs into newExtent with y through a slot ([esp+0x7c]); `.set( .. )`
-// 572/593 (2213 B), x/y stores 566/587.
-// OPEN (pass 9, opus): size 2253 against 2241.  The original's bio block homes the getHeight result (the extent's y, an
-// inline parameter below the 31-entry cut; 41 entries, many tied at 2) and the position Point2I's two constructor
-// parameters ([esp+0x80/0x84], copied to 0x88): every one an inline parameter past the cut.  `newExtent.set( .. )` plus a
-// named `GuiHeadAnimate *head` for the first control gives the position's homes as shipped (572/599, 2227 B, dist 30): the
-// set's y is then the one home short.  Tried on top (grid): the scroll call without its local, `Int32 y;` split, a named
-// `cybrid` string (2243 B but 555 exact), the roster walk with `!=` or an index: none gives 2241 with the score kept.
-// OPEN (pass 10, opus): 599/605 (603), 2241 bytes as shipped.  Cut, proven: with `newExtent.set( .. )` the set's y and the
-// position ctor's x sit at #29/#30 of a 20-entry tie at 2; `--rewrite 'pad@20,pad@21'` gives 599/603 at 2241: two more
-// entries made before them.  The source: `GuiHeadAnimate *head` for the head control and `SimpleText *skill` for the
-// pilot-skill text (each one entry, created early).  Left: the bio's formatControlString evaluates the ternary before
-// the width (`mov ecx,[ebx+0x1a4]`), the original the width first (and `mov ebx,eax` before the pushes); the two
-// sprintf "%d" literals are the pool's (data, not code).  Tried: `( (TextFormat *) ctl )->extent.x`, `(int)` width,
-// `!= 0 ?`, `!p ? empty : p` (598/600), the defaults written out, `ctl->getExtent().x`: the same.
-// OPEN (pass 11, opus): 599/605 (603).  Tried (one grid): `const char *bio = pilot->bioRichText ? .. : empty;` before the
-// call (593), `int width = ctl->extent.x;` (596), both in either order (593-594), `TextFormat *format = (TextFormat *)
-// ctl;` with `format->extent.x` (595), `const char *bio = pilot->bioRichText;` and `bio ? bio : empty` (596): each adds an
-// entry and moves the cut.  Left: the width loaded before the ternary and `mov ebx,eax` before the pushes.
-// OPEN (pass 12, opus): 599/605 (603).  The two "%d" hunks are only the unlocated _DATA base (the original's pool at
-// 0x6e9bf4 is ours byte for byte).  The width needs key 0x40 (reference/BCC32-ALLOCATOR.md) and the code `mov ecx,
-// [ebx+0x1a4]`: `TextFormat &bio = *(TextFormat *) ctl;` with bio.extent.x 569/594 (width first, but `lea`), `Point2I
-// &bioExtent = ctl->extent;` 573/596, `getExtent().x` and `( (TextFormat *) ctl )->extent.x` the same code; `--probe-
-// accessor --within 264-267`: none of 11; `Int32 width` + `alloc --cut`: any -cN 597/602 (2243 B), no MATCH; a
-// by-value `Point2I` accessor's `.x` 570/596 (2302 B), an `Int32` accessor the same code as now (diagnostics).
-// OPEN (pass 13, opus): 599/605 (603).  Folded spellings of the width (`- 0`, `+ 0`, `* 1`, `| 0`) are the same object: the key
-// is taken after folding.  `const Point2I &bioExtent = ctl->extent;` (or `const Int32 &width = ctl->extent.x;`) for the width
-// only, together with the skill text back through `ctl` (one entry fewer): 595/602, 2243 B, the width now loaded first but
-// through `lea eax,[ebx+0x1a4]; mov ecx,[eax]`; with the set's x through it too 575/603, 2260 B.  File-local wrappers
-// (TextFormat *, int width, text), (width, text, TextFormat *) or (TextFormat *, text) reading f->extent.x: 592-593.
 //@WRITTEN 0x004dbd40 GuiPilotSummaryCtrl::load
 void GuiPilotSummaryCtrl::load( const char *name )
 {
    Point2I newExtent;
    bool otherRace;
    StringTableEntry entry = stringTable.insert( name, false );                // 0x004dbd57
    if( entry == pilotName )
       return;
    pilotName = entry;
    CampaignState *pilot = 0;
    const char *empty = SimTagDictionary::getString( manager, IDSTR_NA );       // 0x004dbd7a
    if( !name )
       return;
    for( CampaignState **p = gCampaignRoster.records.begin(); p < gCampaignRoster.records.end(); p++ )
    {
       if( !stricmp( ( *p )->name, name ) )
       {
          pilot = *p;
          break;
       }
    }
    if( !pilot )
       return;
 
    otherRace = stricmp( pilot->race, SimTagDictionary::getString( manager, IDSTR_RACE_CYBRID ) ) != 0;   // 0x004dbddd
 
    GuiHeadAnimate *head = (GuiHeadAnimate *) root->getContentControl()->findControlWithTag( IDPSC_CTRL_ANIMATE_HEAD );
    head->loadSmackerMovie( pilot->headMedia );          // 0x004dbe0d
    head->setSeekToEnd( true );                          // 0x004dbe16
 
    Control *ctl = root->getContentControl()->findControlWithTag( IDPSC_CTRL_TEXT_NAME );
    ( (SimpleText *) ctl )->setText( pilot->name ? pilot->name : empty );      // 0x004dbe4c
 
    ctl = root->getContentControl()->findControlWithTag( IDPSC_CTRL_TXT_CALLSIGN );
    if( otherRace )
    {
       ctl->setVisible( true );
       ( (SimpleText *) ctl )->setText( pilot->callsign ? pilot->callsign : empty );   // 0x004dbe91
    }
    else
       ctl->setVisible( false );
 
    ctl = root->getContentControl()->findControlWithTag( IDPSC_CTRL_TEXT_REPUTATION );
    if( root->getContentControl()->getTag() == IDGUI_SP_MAIN )
       ctl->position.x = otherRace ? 0x92 : 0x92 - 0x1f;
    ctl->extent.set( 0x12c, 0x10 );
    ctl->resize( ctl->position, ctl->extent );                                 // 0x004dbf0c
    ( (SimpleText *) ctl )->setText( ssPilotRankLabel( pilot ) ? ssPilotRankLabel( pilot ) : empty );   // 0x004dbf30
 
-   SimpleText *skill = (SimpleText *) root->getContentControl()->findControlWithTag( IDPSC_CTRL_TEXT_PILOT );
-   skill->setText( ssPilotSkillLabel( pilot ) ? ssPilotSkillLabel( pilot ) : empty );   // 0x004dbf6b
+   ctl = root->getContentControl()->findControlWithTag( IDPSC_CTRL_TEXT_PILOT );
... (83 more lines: git diff -W 09bd63053 95ac9713c -- src/game/code/ssPilotSummary.cpp)
```

## 20. `compareServerListEntries` 0x004e6af0 (src/game/code/ssServerList.cpp, 1161 bytes, was DIFF)

2026-12-08 19:23, merge 95ac9713c.
- compareServerListEntries: MATCH, GameInfo::getVersionNumber() with its local

```diff
@@ -19,229 +19,194 @@ static Int32 gServerSortColumn = 0;
 static bool  gServerSortInc = true;
 
 // 0x004e6af0, 1164 B.  The server list's qsort callback: the sort column picks the key, ties fall to the name, and the result is flipped when the sort is not ascending.
 // The status rank of case 8 is written out for each record, as drawEntry's case 8 is (an inline returning it, as a ternary chain or as returns or a
 // local, compiles to other code).
-// OPEN (pass 2, opus): 274/407 (382 layout-blind).  Left: the original's frame is 4 bigger and loads gServerSortColumn before the pushes; case 2's
-// second version-byte compare recomputes both bytes and passes b's through a stack slot ([ebp-8]), ours reuses a's from the first compare.  Tried:
-// every order of the six declarations (+1 at best), `Int32 vb` before the second compare, `(Int32)` on it, `tie = ( .. == .. )`, the operands swapped.
-// OPEN (pass 3, opus): 279/407 (382).  --flow names the same thing (the version byte computed 4 times against 3).  Tried: a GameInfo member inline
-// `Int32 getVersion() const { return ( serverFlags >> 24 ) & 0xff; }` at both compares or the second only: identical code (header reverted).  The
-// list view's own read (line ~547, `Int32 ver`, also through a frame slot) may share the form.
-// OPEN (pass 4, opus): 281/407 (384), unchanged.  Read at 0x004e6ce3..0x004e6d2d (edi = a, esi = b by the stricmp pushes):
-// A = (a>>24)&0xff in EAX, B in EDX, `cmp eax,edx; setl bl` (less = A < B, less is EBX), then B again into EDX, through
-// [ebp-0x8] into ECX, A again into EAX, `cmp; jne` for the tie.  A 4-byte value homed with free scratch registers is not a
-// plain int (that would be a candidate): an aggregate, an address-taken value, or a value bound to an out-of-line reference.
-// Tried (each alone): `if( B == A ) tie = true; else less = B > A;` (377), the same with `A == B` (380), `less = B > A; if(
-// B == A ) ..` (378), `less = A < B; if( A == B ) ..` (378).  --flow: the version byte 4 times against 3.
-// OPEN (pass 5, opus): 281/407 (384), unchanged; frame 4 against the original's 8: B's 4-byte slot at [ebp-0x8] below the
-// bools is the only difference in the frame.  Tried for the second compare (each alone): `== (UInt32)( B )` (383),
-// `( (UInt32) b->serverFlags >> 24 ) & 0xff` (384, same code), `!( A != B )` (383), `tie = A == B ? true : tie` (384, same
-// code), `A - B == 0` (384), `if( A == B ) tie = true; else tie = false;` (384).  Left: what declares B's home.
-// OPEN (colouring pass, opus, 2026-12-02): every candidate has the original's register (alloc --against); exact 281 against layout 384 is stack offsets (the frame), not colouring.
-// OPEN (pass 6, opus): 281/407 (384).  --flow: the version byte computed 4 times against 3 (as passes 3-5).  drawEntry's
-// `Int32 ver` (line ~561) also goes through a frame slot: the same unknown form at both sites.  Not reworked this pass.
-// OPEN (pass 7, opus): 281/407 (384).  The original's case 2 after `stricmp == 0`: A = (a>>24)&0xff EAX, B EDX, `cmp; setl bl` (less);
-// then B LOADED AGAIN (no CSE with the first compare although EDX still holds it), stored to a 4-byte home [ebp-0x8] (declared after
-// tie: the frame is 8) and reloaded into ECX, A loaded again, `cmp eax,ecx; jne`, tie = true.  The prologue's early gServerSortColumn
-// load follows once the frame is 8.  Diagnostics (not source): `const Int32 &vb = B; if( A == vb )` 317/386 (frame and prologue right,
-// B reused from the first compare and read through `lea eax,[ebp-8]`); `Int32 vb = B; (void) &vb;` 318/387 (the store and reload
-// right, B reused); `static inline bool eq( const Int32 &x, const Int32 &y )` for the second test 359/393 (both bytes recomputed,
-// but the bool materialised `sete cl; test`, frame 4).  So: an address-taken Int32 home for B AND a break of the CSE between the
-// two compares.  Tried with no gain: `Int32 vb` / `const Int32 vb` at the top or before the test, `{ }` blocks round either compare,
-// UInt8 casts on either side, a bitfield view, `( A == refOf( B ) )` 391 (an inline returning `const Int32 &`).
-// OPEN (pass 8, opus): 281/407 (384).  Proved (ssm try, diagnostics only): drawEntry's `ver` slot is NOT the same form (alloc --frame:
-// `ver` BELOW THE CUT, #39 of 50; this function has 27 entries, no cut).  A store to an address-taken home in a statement of its own
-// makes the NEXT statement reload A (`Int32 vb = B; if( A == max( vb, vb ) )` 393, 1163 bytes), but then B is the CSE of the first
-// compare (and the first compare's operands swap: eax=B, setg); a home written inside the if (`( vb = B )` assigned in the
-// condition: vb homed; `max( B, 0L )`; `probeVal( B )` by value through a `const Int32 &` inline: 391) stores B fresh but compares
-// the register copy and keeps A's CSE.  The original needs both: B fresh AND stored before A is evaluated in a later statement, then
-// read back from the slot.  Spellings of the first compare (`& 255`, `0xffL`, `24L`, `(int)`) are CSE-inert.  No natural form found.
 //@WRITTEN 0x004e6af0 compareServerListEntries
 static int __cdecl compareServerListEntries( const void *pa, const void *pb )
 {
    bool less = true;
    ESCSDelegate::GameInfo *a = *(ESCSDelegate::GameInfo **) pa;
    ESCSDelegate::GameInfo *b = *(ESCSDelegate::GameInfo **) pb;
    bool done = false;
    bool tie = false;
    int r;
 
    if( gServerSortColumn > 3 && gServerSortColumn < 8 )
    {
       if( !a->hasInfo && !b->hasInfo )
       {
          r = stricmp( a->name, b->name );
          if( r == 0 )
             tie = true;
          else
             less = r < 0;
          done = true;
       }
       else
       {
          if( !a->hasInfo )
             return 1;
          if( !b->hasInfo )
             return -1;
       }
    }
    if( !done )
    {
       if( gServerSortColumn != 0 && gServerSortColumn < 8 && gServerSortColumn != 3 )
       {
          if( !a->responded && !b->responded )
          {
             r = stricmp( a->name, b->name );
             if( r == 0 )
                tie = true;
             else
                less = r < 0;
             done = true;
          }
          else
          {
             if( !a->responded )
                return 1;
             if( !b->responded )
                return -1;
          }
       }
    }
    if( !done )
    {
       if( gServerSortColumn > 3 && gServerSortColumn < 8 && gServerSortColumn != 6 )
       {
          if( a->pingOnly && a->pingOnly )      // the shipped test reads a's flag twice
          {
             r = stricmp( a->name, b->name );
             if( r == 0 )
                tie = true;
             else
                less = r < 0;
             done = true;
          }
          else
          {
             if( a->pingOnly )
                return 1;
             if( b->pingOnly )
                return -1;
          }
       }
    }
    if( !done )
    {
       switch( gServerSortColumn )
       {
          case 0:
             r = stricmp( a->name, b->name );
... (112 more lines: git diff -W 09bd63053 95ac9713c -- src/game/code/ssServerList.cpp)
```

## 21. `SimGui::HudMapView::drawSensorRangeRings` 0x00512b58 (src/game/code/ssMapViewSave.cpp, 1460 bytes, was DIFF)

2026-12-08 19:23, merge 95ac9713c.
- drawSensorRangeRings: MATCH, the table loop as a plain for with its own counter
- drawSensorRangeRings: 390/391, a named clip rect and the fill arm ending in continue

```diff
@@ -1119,135 +1119,80 @@ static float   sMapRingUnit[ SS_HUD_MAP_RING_POINTS ][ 2 ];
 static bool    sMapRingBuilt = false;
 
 // 0x00512b58, 1,450 B, `ret 8`.  Ghidra labels it "PointArray" only because its first callee is the TS::PointArray constructor; it draws, for every
 // icon with a sensor range, a ring of that range (scaled by the zoom) around the icon: a translucent filled polygon through a PointArray (fill slot by the
 // icon's flag byte) or, for category-5 icons while the map cheat is on, a team-coloured outline.  The 31-point unit circle is built on the first call.
-// OPEN: the table build gives the counter esi and the walking pointer edi (shipped: the reverse), and the viewport reloads sfc for each of the four
-// clip fields where the shipped code computes &clipRect once into eax; the rest is the shipped body. A separate counter
-// for the table loop (block or loop scope, or shared with the ring loops' j) goes to the stack, not edi; a named clip pointer/reference or an inline taking the RectI
-// spills it to the stack; sfc->clipRect direct and uncast arguments change nothing.  Also tried: a hand-walked Point2F pointer in the table loop (the
-// same code), the RectF as a temporary in the PointArray constructor (Tribes' FearGuiTSCommander form), a RectI pointer or reference local (worse).
-// OPEN (pass 2, opus): 357/391 (layout 370), 1468 bytes against 1460, unchanged.  Sweep d chain refused: `for (Int32 i ...)` in both loops instead of the shared `Int32 i;` and `p = p + Point2F(..)` for `p += Point2F(..)` give layout 381 but exact 219 and 1536 bytes (a by-value Point2F temporary the original does not build; `p = p +` alone: 372 / 282, 1516 bytes).
-// OPEN (pass 3, opus): one `Int32 i, j;` for the table and both ring loops gives the shipped 1460 bytes but 279 / 368; with a
-// `const RectI *clip = sfc->getClipRect();` the clip spills (228 / 369, 1480 B); `const RectI &clip` the same.
-// OPEN (pass 4, opus): 357/391 (370).  `alloc --scratch` #23 (the third clip field EAX against EDX, "not explained") is
-// the re-read of sfc: the original's &clipRect is one candidate in EAX, which a named clip local gives only past the
-// 31-entry cut (frame +4: `RectI *clip` and `RectF viewport( clip->upperL.x, .. )` uncast too, 228/369).  The table loop's
-// i/pointer swap is the same cut.  Not reached: `alloc --against --solve` for the entry one too many.
-// OPEN (pass 5, opus): 357/391 (370).  Tried with --combine: one `Int32 j;` for the two ring loops (290/368, the shipped 1460
-// bytes), `const RectI *clip = sfc->getClipRect();` (228/369), both (277/369), teamColor not named (272/338): none above 370.
-// OPEN (pass 6, opus): 357/391 (370).  `--frame`'s "4-byte home between angle and the viewport's <temp>" is a mispairing:
-// both frames hold sfc, angle, the RectF constructor's four floats, radius at the same offsets (the original's x/y floats
-// fill -0xc/-0x10 from one `add eax,0xc` pointer, ours re-reads sfc each time).  `alloc --against --solve --solve-budget
-// 150`: no single change of the 54-entry table improves (147 compiles).  Left: the &clipRect pointer as one candidate.
-// OPEN (pass 7, opus): the table build's i/pointer swap is not the cut: i is c2 (65.6, #1, ESI) and the induction pointer
-// c46 (10.6, #10, EDI), both far above the 31st; the table rewrite with the pointer ranked above i (#1 or #0) gives 232 and
-// 207 (from 357).  The original's colouring order there is still unexplained.
-// OPEN (pass 8, opus): 357/391 (370), `--flow`: same computation (391 features); two hunks only: the table loop's i/pointer
-// swap and the clip's `add eax,0xc` pointer.  `--shapes declmove,declswap,wrapblock,bodydecl,forscope,splitcounter --climb
-// --beam 3` (21 variants): nothing.
-// OPEN (pass 9, opus): 357/391 (370).  `--ranges`: i is ONE entry live in both the table loop (1207-1214) and the icon
-// loop, so it takes ESI for both; the original has i ESI in the icon loop and EDI in the table loop: two variables.  A
-// separate table counter (`for (Int32 k = 0; ..)`, or k at the top with `for (Int32 i = 0; ..)` for the icons) gives the
-// induction pointer the original's ESI (`--ranges`: @temp10 ESI) but k falls below the 31-entry cut (its uses go to the
-// pointer: about 4.5 against the cut's 7.52) and is homed: 377 layout but 1484 bytes.  Sharing the table counter with a
-// ring loop's j (`Int32 i, j;`): 378/376/377 at 1480/1472 bytes (j is homed in both).  So the original's table counter
-// is a register candidate above the cut: more weight on it, or about four entries fewer above it.  `float angle`,
-// `float radius`, `UInt32 teamColor`, `ring[]` declared at the top: same layout (offsets only).
-// OPEN (pass 10, opus): 367/391 (380), 1468 bytes.  The table loop has its own counter k (EDI, the pointer ESI as shipped):
-// as `for (k = 0; ; ) { ..; k++; if (k >= N) break; }` the loop holds a break, so `if (!sMapRingBuilt)` does not fold and
-// k weighs 9 (as a plain for: 4.54, #34, below the cut at 7.52; proved with `alloc --rewrite 'c2@29'`: the table loop's
-// registers and the frame come right).  The ring loops keep a j each (`--frame`: two offsets in the original).  Left: the
-// viewport's `add eax,0xc` (&clipRect once in EAX) and `xor edi,edi` before the angle store; `const RectI *clip =
-// sfc->getClipRect();` spills (238/380, 1484 B), `for (Int32 k = 0; ; )` 365/379.  PROVED: with that clip local,
-// `alloc --sub <clip> --rewrite 'c40@29,-c12'` (or `-c14`, teamColor) gives 390/391 at 1460 bytes: the original names the
-// clip pointer as a candidate and has one entry fewer above it.  The weights: clip 5 (def + 4 reads, top) ranks #36 behind
-// current 7.52, offset 6.02, a <temp> 6.01, @temp34 6.01 (not &clipRect: `c53@29,-c12` 363), a <temp> 5.02; c12 is an
-// aggregate <temp> of 48.09 uses (prio 9.03) live through the function, teamColor 10.02 (homed in both).  So the clip value
-// weighs more than 7.52 in the original (an inline's reference parameter is a temporary: doubled) and c12 or teamColor
-// is not an entry there.  Not found which.
-// OPEN (pass 11, opus): 367/391 (380).  With the clip local: `alloc --rewrite 'c40@29,-c25'` (the SECOND ring loop's j out
-// of the table) also gives 390/391 at 1460 B, as `-c12`/`-c14` do: any one entry fewer above #29 once clip weighs > 9.
-// `alloc --source --target-from-rewrite 'c40@29,-c12'`: no weight-only rewrite within depth 4 (clip 4.00 uses short of k).
-// `--cut` with clip: no single trial matches (clip in at #30: 229/387).  Tried with clip: `if( !( range > 0 ) ) continue;
-// else {..}` (no change), teamColor declared at the top (228/377), `--shapes ifchain,gatenest,elsebreak,earlyblock,
-// elsereturn,forwhile,caseblock --climb --beam 3` (18 variants, none rise); with --combine: one `Int32 j;` for both ring
-// loops (alone 290/378 at 1460 B; with clip 279/379), `for (Int32 k = 0; ; )` (365/379; with clip 238/380).  The proven
-// table's one remaining hunk is the table loop's `xor edi,edi` scheduled above the angle store (the original has a label
-// between them: k declared by the for header, which also moves k's entry).  Not tried: clip as an inline's reference
-// parameter (doubled weight), the second ring loop with a lighter counter.
 //@WRITTEN 0x00512b58 SimGui::HudMapView::drawSensorRangeRings
 void HudMapView::drawSensorRangeRings(GFXSurface *sfc, Point2I offset)
 {
-   Int32 i, k;
+   Int32 i;
    if (!sMapRingBuilt) {
       float angle = 0.0f;
-      for (k = 0; ; ) {
+      for (Int32 k = 0; k < SS_HUD_MAP_RING_POINTS; k++) {
          sMapRingUnit[k][ 0 ] = cos(angle);
          sMapRingUnit[k][ 1 ] = sin(angle);
          angle = SS_HUD_MAP_RING_ANGLE_STEP + angle;
          if (fabs(sMapRingUnit[k][ 0 ]) < SS_HUD_MAP_RING_SNAP)
             sMapRingUnit[k][ 0 ] = 0.0f;
          if (fabs(sMapRingUnit[k][ 1 ]) < SS_HUD_MAP_RING_SNAP)
             sMapRingUnit[k][ 1 ] = 0.0f;
-         k++;
-         if (k >= SS_HUD_MAP_RING_POINTS)
-            break;
       }
       sMapRingBuilt = true;
    }
 
    sfc->setFillMode(GFX_FILL_CONSTANT);
    sfc->setShadeSource(GFX_SHADE_NONE);
    sfc->setHazeSource(GFX_HAZE_NONE);
    sfc->setTransparency(false);
-   RectF viewport(static_cast<float>(sfc->getClipRect()->upperL.x), static_cast<float>(sfc->getClipRect()->upperL.y),
-                  static_cast<float>(sfc->getClipRect()->lowerR.x + 1), static_cast<float>(sfc->getClipRect()->lowerR.y + 1));
+   RectI *clip = sfc->getClipRect();
+   RectF viewport(static_cast<float>(clip->upperL.x), static_cast<float>(clip->upperL.y),
+                  static_cast<float>(clip->lowerR.x + 1), static_cast<float>(clip->lowerR.y + 1));
    TS::PointArray points(sfc, viewport);
    points.reset();
    points.useIntensities(false);
    points.useTextures(false);
    points.useBackFaceTest(false);
    points.useHazes(false);
    TS::VertexIndexPair ring[SS_HUD_MAP_RING_POINTS];
    for (i = 0; i < m_icons.size(); i++) {
       if (m_icons[i].sensorRange > 0.0f) {
          float radius = m_icons[i].sensorRange * m_mapScale;
          if (m_icons[i].recordCategory != SS_HUD_MAP_OUTLINE_RING_CATEGORY) {
             sfc->setAlphaSource(GFX_ALPHA_FILL);
             sfc->setFillColor(m_icons[i].unclassifiedIconByte ? SS_HUD_MAP_RING_SLOT_SET : SS_HUD_MAP_RING_SLOT_CLEAR, SS_HUD_MAP_RING_PALETTE_KEY);
             for (Int32 j = 0; j < SS_HUD_MAP_RING_POINTS; j++) {
                Point3F p(sMapRingUnit[j][ 0 ], sMapRingUnit[j][ 1 ], 0.0f);
                p *= radius;
                p += Point3F(m_icons[i].mapPosition.x * m_mapScale + offset.x, m_icons[i].mapPosition.y * m_mapScale + offset.y, 1.0f);
                ring[j].fVertexIndex = points.addProjectedPoint(p);
             }
             points.drawProjectedPoly(SS_HUD_MAP_RING_POINTS, ring, 0);
+            continue;
          }
-         else if (sMapCheatEnabled) {
+         if (sMapCheatEnabled) {
             sfc->setAlphaSource(GFX_ALPHA_NONE);
             UInt32 teamColor = ssTeamColourCodeFromMask(m_icons[i].teamMask);
             Point2I previous;
             Point2I current;
... (23 more lines: git diff -W 09bd63053 95ac9713c -- src/game/code/ssMapViewSave.cpp)
```

## 22. `Flyer::updateGroundNavigationState` 0x0043ec90 (src/game/code/ssFlyerMovement.cpp, 3224 bytes, was DIFF)

2026-12-08 18:27, merge 09bd63053.
- Flyer::updateGroundNavigationState: MATCH, toTarget.set( delta.x, delta.y ) and *= on it

```diff
@@ -1377,456 +1377,406 @@ void Flyer::updateAirborneMovementState()
 //=================================================================================================
 // 0x0043e9bc settleVehicleOntoTerrain (Ghidra's name is right): processEvent's 0x405 arm, the warp.  The event carries a world transform at +0x20
 // (a TMat3F; its position is the event's +0x48).  Always answers FALSE (the shipped routine's only EAX write is `xor eax,eax`).
 //
 //   when the eye flag (hudAttached) is set the arm only stores the event's position as the cockpit point (cockpitPoint) and returns;
 //   otherwise the world transform is replaced by the event's, and ON THE SERVER:
 //       the terrain height under the position (Vehicle::getTerrainHeight): if the position is lower than the box's half height above it
 //           (halfExtents.z), it is raised to height + half height;
 //       then up to 100 times (the counter IS incremented here, unlike the Tank's warp): the container query for everything of mask 0x4200
 //           (excluding this object) inside the box position +- 2 * definition->settleExtent; none found: stop; else the position rises
 //           10 units and the query repeats;
 //   then ( server or not ): setPosition( the transform, force ), resetMovement, zero linear velocity;
 //   on the server: repl.replicateStamp = objectClock - 1.0 (so the next pass is not gated), replicateMovementAt60Hz, setMaskBits( 0x800 ).
 //=================================================================================================
 //@WRITTEN 0x0043e9bc Flyer::settleVehicleOntoTerrain
 bool Flyer::settleVehicleOntoTerrain( const SSFlWarpEvent *ev )
 {
    if( hudAttached )                                                           // 0x0043e9c5..0x0043e9cd
    {
       cockpitPoint = ev->transform.p;                                        // 0x0043e9cf..0x0043e9ec
       return false;
    }
 
    publishedTransform = ev->transform;                                             // 0x0043e9f1..0x0043e9ff  rep movsd x13
 
    SimManager *mgr = getManager();
    if( mgr != 0 && mgr == SimGame::get()->getManager( SimGame::SERVER ) )  // 0x0043ea01..0x0043ea1d
    {
       float height;
       if( getTerrainHeight( &publishedTransform.p.x, &height ) )           // 0x0043ea23..0x0043ea34
       {
          if( publishedTransform.p.z - height < halfExtents.z )                    // 0x0043ea36..0x0043ea48
             publishedTransform.p.z = height + halfExtents.z;                      // 0x0043ea4a..0x0043ea53
       }
 
       const float probe = definition()->settleExtent;                   // 0x0043ea59..0x0043ea65
       Point3F extent( probe, probe, probe );                               // 0x0043ea69..0x0043ea95
       extent *= 2.0f;                                                      // 0x0043ea99..0x0043eabf
 
       SimContainer *container = static_cast<SimContainer *>( getManager()->findObject( (SimObjectId) 7 ) );   // 0x0043eac3..0x0043ead0
       SimContainerQuery query;
       query.id     = getId();                                              // 0x0043ead2..0x0043ead5
       query.type   = (UInt32) -1;                                          // 0x0043eadb
       query.mask   = 0x4200;                                               // 0x0043eae3
       query.detail = 0;                                                    // 0x0043eaeb
 
       Int32 attempts = 0;                                                  // 0x0043eaef
       while( attempts++ < 100 )                                            // 0x0043ebcd..0x0043ebd3
       {
          query.box.fMin = publishedTransform.p;                                      // 0x0043eaf6..0x0043eb0a
          query.box.fMin -= extent;                                         // 0x0043eb14..0x0043eb34
          query.box.fMax = publishedTransform.p;                                      // 0x0043eb38..0x0043eb52
          query.box.fMax += extent;                                         // 0x0043eb56..0x0043eb76
 
          SimContainerList list;                                            // 0x0043eb7a..0x0043eb7e
          container->findIntersections( query, &list );                     // 0x0043eb83..0x0043eb8f  vtable +0x8c, the answer discarded
          if( list.size() == 0 )                                            // 0x0043eb95..0x0043eb9b
             break;
          publishedTransform.p.z += 10.0f;                                            // 0x0043ebad..0x0043ebc2
       }
    }
 
    (void) SimMovement::setPosition( publishedTransform, true );                      // 0x0043ebd9..0x0043ec12  setPosition( copy, 1 )
    resetMovement();                                                        // 0x0043ec17..0x0043ec19  0x004389b8
    setLinearVelocity( Vector3F( 0.0f, 0.0f, 0.0f ) );                      // 0x0043ec1e..0x0043ec36  0x0059494c
 
    mgr = getManager();
    if( mgr != 0 && mgr == SimGame::get()->getManager( SimGame::SERVER ) )  // 0x0043ec3b..0x0043ec53
    {
       repl.replicateStamp = objectClock - 1.0f;                                 // 0x0043ec55..0x0043ec61
       replicateMovementAt60Hz();                                           // 0x0043ec67..0x0043ec69  0x00441838
       setMaskBits( 0x800 );                                                // 0x0043ec6e..0x0043ec75  0x0059a40c
    }
    return false;                                                           // 0x0043ec7a
 }
 
 //=================================================================================================
 // 0x0043ec90, 3,224 B -- updateGroundNavigationState.  `void`: both call sites discard EAX.
 //=================================================================================================
-// OPEN: one instruction: the original emits `lea eax,[this+0x94]` (row0's getTransform) after both toTarget multiplies, ours
-// between them.  (The tables now resolve to flyerMotion's data at 0x6ccc10; the 2-to-3 test is one && chain.)  Tried with ssm
-// try: --probe (no hit), stage/toTarget as Point2F( x, y ), copy, two component stores, assignment, `toTarget = delta`,
-// `(Point2F) delta`, nav.deltaXY, `*= 1.0f / range`, `normalize( 1.0f, range )`, `/= range`; hoisting stage, invRange,
-// forward, alongTrack, row0, row1 to the function top; `*=` against `= x * y`.  The `(void) container;` in arm 7 keeps ebp
-// reserved so m_dot's two pointer temps both go to the stack as shipped (+36 exact); the original has no visible use there.
-// Dead mention: (a) `if( a && b )` as nested ifs for the arm-7 test gives the same score with the mention kept and no
-// score without it (3200 B, 605 exact); (b), (c) do not apply (container is a local from findObject, used once in arm 2).
-// OPEN (pass 2, opus): 0x0043efe7 is the only hunk.  Tried: `toTarget = stage; toTarget *= 1.0f / nav.range2D;` (782),
-// `toTarget.set( stage.x, stage.y )` and `toTarget( stage.x, stage.y )` before `*=` (779, 3256 B), components then `*=` (784).
-// OPEN (pass 3, opus): the `(void) container;` stand-in in arm 7 is removed (maintainer's ruling): 784 -> 627 exact, 777 layout,
-// 3224 -> 3200 B.  What it stood for: the original keeps container (EBP, from findObject to arm 2's findLOS) out of reach of
-// arm 7's m_dot( nav.deltaXY, lVelocity ), whose two address temporaries go to frame slots there; ours gives one of them EBP
-// (`lea ebp,[ebx+0xd38]; push ebp`) and the frame is 4 bytes smaller.  The original has a mention of container (or a heavier
-// candidate) lexically after arm 7's test that leaves no code.  Not a scratch-register difference.
-// OPEN (pass 4, opus): 627/785 (777).  `alloc --frame`: the original has a 4-byte home between m_dot's `t` (line ~1736) and
-// the itoa `<temp>`: arm 7's m_dot pointer temporary that ours gives EBP (#29 of 59, priority 0.26, ties #27..#31) is a home
-// there.  The solve finds no priority change (best: `column` out, 691).  Tried singly: `float dot = m_dot( nav.deltaXY,
-// lVelocity ); if( dot < 0.0f ..` 780/780 (adds fstp/fld the original lacks), `float lenSq = m_dot( v, v );` 702/780, `float
-// speedSq = ..;` 775/775, `float maxSpeed = definition()->maxFlightSpeed;` 688/774, `float dz = delta.z;` in arm 7 684/776;
-// the sweep's `float z; z = delta.z;` in arm 6 (774 exact) is a locator.  Left: the value that keeps EBP (or one more 0.26
-// candidate ahead of the m_dot temporaries) in arm 7 with no code of its own.
-// OPEN (pass 5, opus): 627/785 (777), not changed.  `--frame` again: the same 4-byte home after `t` (ours 404 bytes, the
-// original 408), the itoa <temp> #32 of 59 just below the cut: the same cut question as pass 4.
-// OPEN (pass 6, opus): cut, PROVEN by a table rewrite: arm 7's two m_dot pointer temporaries out (c39, c40, 0.258, #29/#30,
-// tied with c28/c29 before them) and two register-free entries in their place (`insert c5@29,c2@30;out c39,c40`): 784/785 at
-// 3224 bytes, every hunk but the `lea eax,[this+0x94]` emission order.  Moving the itoa <temp> c35 in instead is worse (571),
-// so the original has two entries >= 0.258 made before c39 that hold no register (floats, aggregates' parts), or the two
-// temporaries lighter.  The overshoot `if( !nav.announced ) { if( m_dot(..) < 0 || .. ) { .. if/else .. } }` is not halved
-// (the block holds the itoa if/else); not found: which natural form adds the two entries or halves them.
-// OPEN (pass 7, opus): cut: target as pass 6 (`--rewrite` c5@29,c2@30,-c39,-c40: 784/785).  The original's frame is ours
-// plus c39's home and nothing else (flMax's two temps at 0x54/0x58, arm 5's idbuf 0x5c, c39/c40 0x68/0x6c, arm 7's idbuf
-// 0x70, t 0x98 there): so the two entries are EXISTING register-free records made before c39 rising to >= 0.26, not new
-// locals (a new float adds a home).  The only float below 0.26 made before c39 is arm 2's `t` (c34, 0.17).  Tried:
-// `query.box.fMax *= 10.0f; query.box.fMax += query.box.fMin;` (the same output: the constant is propagated, no entry),
-// `toTarget *= invRange;` 698/777 3224 B (adds a float home and a copy), `float speed = ..; t = range2D / speed;` 731/776,
-// `alongTrack = m_dot( Point2F( .. ), Point2F( .. ) )` 532/765, one function-level `float t;` for both arms 583/775.
-// OPEN (sweep j, 2026-12-02): a locator: arm 6's `float z; z = delta.z; if( z > 2.0f ) .. else if( delta.z < -2.0f )` gives
-// 774/785 (779) at 3224 bytes (the same with `{ float dz = delta.z; .. }`; z in both tests 737/774): one more float entry
-// above c39 puts arm 7's first m_dot pointer in its home.  Not the source: ours then copies delta.z (`mov ecx,[esp+S]; mov
... (342 more lines: git diff -W 5be98da55 09bd63053 -- src/game/code/ssFlyerMovement.cpp)
```

## 23. `ESCSDelegate::onConnectionAccepted` 0x0045e9cc (src/game/code/ssShippedCSDelegate.cpp, 2608 bytes, was DIFF)

2026-12-08 18:27, merge 09bd63053.
- ESCSDelegate::onConnectionAccepted: MATCH, one flag read by value into by-value setters

```diff
@@ -397,343 +414,293 @@ bool ESCSDelegate::playDemo(const char *fileName)
 //@WRITTEN 0x0045e2d0 buildConnectPacket
 void ESCSDelegate::ssBuildConnectPacket(DNet::VC *vc)
 {
    Net::PacketStream *stream = new Net::PacketStream(vc, Net::PacketStream::ReplyMode, NULL);
    int id = managerIdGenerator.alloc();
    manager->addObject(stream, id);
 
    BitStream reply(vc->getDataBuffer(), 200);
    reply.writeInt(id, 32);
    reply.writeInt(manager->getId(), 32);
 
    size_t nameLen = strlen(g_ssServerName);
    reply.write(UInt8(nameLen));
    reply.write(nameLen, g_ssServerName);
 
    reply.write(g_ssMaxPlayers);
    reply.write(ssSpawnLimit);
    reply.write(ssFragLimit);
    reply.write(g_ssMissionMinutes);
    reply.write(g_ssMaxTechLevel);
    reply.write(g_ssMaxCombatValue);
    reply.write(g_ssMaxMass);
    reply.write(g_ssTeamCombatCap);
    reply.write(g_ssTeamMassCap);
    reply.write(UInt8(g_ssTeamsEnabled));
    reply.write(g_ssDropInAllowed);
    reply.write(g_ssAllowMixedTech);
    reply.write(UInt8(!g_ssTeamsEnabled ? 0x0f : g_ssAllowedTeamMask));
    reply.write(g_ssVehicleReserialise);
    reply.write(Point2F(g_ssWorldBoundsX, g_ssWorldBoundsY).x);
    reply.write(Point2F(g_ssWorldBoundsX, g_ssWorldBoundsY).y);
    ssPackTeamHostility(&reply);
 
    // Each run holds its table's address in ESI for the whole run (0x0045e65f / 0x0045e755 / 0x0045e843): the count is
    // read at +0x0 and the record pointers at +0xc on every pass.
    VectorPtr<VehicleDefinition *> *defs = &gSsVehicleDefinitions;      // ds:0x00737804
    reply.write(UInt8(defs->size()));
    Vector<SSPermissionEntry> permissions;
    int i;
    for(i = 0; i < defs->size(); i++)
    {
       SSPermissionEntry entry;
       entry.id = (*defs)[i]->definitionId;            // 0x0045e6a6
       entry.allowed = (*defs)[i]->allowed;  // 0x0045e6b6
       permissions.push_back(entry);
    }
    m_qsort(permissions.address(), permissions.size(), sizeof(SSPermissionEntry), compareIntsDescending);
    for(i = 0; i < permissions.size(); i++)
       reply.writeFlag(permissions[i].allowed);
 
    // ds:0x0073601c.
    permissions.clear();
    VectorPtr<SSComponent *> *components = &g_ssComponentEntries;      // ds:0x0073601c, the count read at +0x0 and the entry pointers at +0xc
    reply.write(UInt8(components->size()));
    for(i = 0; i < components->size(); i++)
    {
       SSPermissionEntry entry;
       entry.id = (*components)[i]->key;               // 0x0045e787
       entry.allowed = (*components)[i]->allowed;
       permissions.push_back(entry);
    }
    m_qsort(permissions.address(), permissions.size(), sizeof(SSPermissionEntry), compareIntsDescending);
    for(i = 0; i < permissions.size(); i++)
       reply.writeFlag(permissions[i].allowed);
 
    permissions.clear();
    VectorPtr<SSWeaponTypeDefinition*> *types = &gSsWeaponTypes;      // ds:0x00738864
    reply.write(UInt8(types->size()));
    for(i = 0; i < types->size(); i++)
    {
       SSPermissionEntry entry;
       entry.id = (*types)[i]->weaponId;                  // 0x0045e883
       entry.allowed = (*types)[i]->allowed;       // 0x0045e892
       permissions.push_back(entry);
    }
    m_qsort(permissions.address(), permissions.size(), sizeof(SSPermissionEntry), compareIntsDescending);
    for(i = 0; i < permissions.size(); i++)
       reply.writeFlag(permissions[i].allowed);
 
    Console->printf("connect size: %d", reply.getBytePtr() - vc->getDataBuffer());
    vc->accept(vc->getDataBuffer(), reply.getBytePtr() - vc->getDataBuffer());
    addStreamClients(stream);
    vc->userData = (DWORD) stream;
 }
 
 // The connect reply -- ESCSDelegate::onConnectionAccepted, 0x0045e9cc (Ghidra: buildScopeAndCameraInfo).  It reads
 // the reply buildConnectPacket (0x0045e2d0, ssShippedCSDelegate.cpp) wrote, field for field, applying each value as
 // it goes: the server's name and limits, the team table and the three content-permission runs.
 //
 // Shipped Starsiege has no Tribes DataBlockManager and no packet-stream teardown here: the datablock store is the
 // static gCampaignDataBlocks.
 //
-// OPEN (1.004, opus): 1.004 0x0045ffa8 drops one int read-and-clamp and adds a fifth bool read; every bool read keeps the target's shape (the zeroed read byte, then a 1-byte record BELOW it holding sb != 0, reloaded into DL for the global's store), and the teamMask read keeps its own (teamMask, then ssSetAllowedTeamMask's by-value copy below it, reloaded into CL): the bool reads are the teamMask read's two-home shape with the != 0 between, i.e. each bool is a 1-byte record made after the read's byte (an inline's by-value parameter or result), not a bool declared before the read.  Tested (locators, not kept): a file-local `bool readFlag( StreamIO & )` (UInt8 sb = 0; read; return sb != 0) feeding by-value bool setters, or a `bool b = sb != 0; *d = b;` read inline with the global passed: each gives the original's slot order (sb -0x5d, value -0x5e, ..; exact 607 and 610 against 597) and the same layout 647: what is left is the next read's `lea ecx` requested before the setne (the original's AL and DL, ours CL and AL with `mov edx,1` early); UInt8 reads with setters 600..610 exact, 643..652 layout; `bool x; read( &x ); setter( x )` 666 layout but 2640 bytes (one home too many: the setter's copy); readFlag stored straight to the global 419/641.
 //@WRITTEN 0x0045e9cc ESCSDelegate::onConnectionAccepted
-// OPEN: 483 of 689 (646 by layout; flags declared at their reads, +6).  The shipped frame gives each read's inline byte (StreamIO::read's `sb`)
-// its slot BEFORE the bool it fills (sb -0x5d, teams -0x5e, next sb -0x5f ...); ours the bool first; a shared flag local loses (634).
-// Left: (1) the five bool/byte reads go through StreamIO::read( bool * ) into locals and then the globals,
-// which gives the original's temp-and-reload, but the conversion lands in CL (original AL) and the frame is 4 bytes too large; the invented
-// ssReadBool/ssReadByte helpers scored 571/639 and were replaced by the engine's own inline; one shared `flag` local 632, reads first and
-// stores after 632; (2) the tail's `canvas`: the original keeps the raw findObject result in EBX, ours spills it (raw local, `register`, canvas declared first, `i`
-// scoped per loop: no gain or worse); (3) register order of `mov eax,A`/`xor edx,edx` after two of the clears.
-// OPEN (pass 3, opus): 597/689 (647), 2604 bytes: sweep d kept in its plain spelling, the blacklist loop by index (`g_ssClientVehicleBlacklist[ j ]`, no walking pointer) and the component loop on `g_ssComponentEntries` itself (the sweep wrote `( &g_ssComponentEntries )->size()`, the same code).  Left as before; --class names the referent `_g_ssComponentEntries` as ours only.
-// OPEN (pass 2, opus): unchanged.  Compared with Tribes' FearCSDelegate::onConnectionAccepted (shares only the BitStream/pstream
-// head, already matched).  Tried: `bs.read( &g_ssTeamsEnabled );` with no `teams` local (488 exact but 642 layout: not kept).
-// OPEN (pass 4, opus): 597/689 (647).  `alloc --scratch` #143: the `(sb != 0)` setne is AL in the original ("a candidate"),
-// CL in ours, with the global stored from DL after reloading the bool: the same frame order as above (sb homed before the
-// bool it fills).  Tried: `bool teams, dropIn, allowMixedTech;` in one declaration (599/647), each read and store on its
-// own line (same code), one `flag` for teams and dropIn (576/648).  Our StreamIO::read( bool * ) is Tribes' text.
-// OPEN (pass 5, opus): 597/689 (647), unchanged.  `--scratch` #143 again: after `mov al,[sb]` (#142) the round is {ECX},
-// so ours setne's CL; the original's AL needs a full or empty round there, i.e. the next read's `lea ecx` (#145 in ours)
-// requested BEFORE the setne, which is what the original's order shows (`mov al,[sb]; lea ecx,[next sb]; test; setne al`).
-// The frame says why: the original homes each read's `sb` ABOVE the bool it fills (sb -0x5d, teams -0x5e), ours the bool
-// first (teams -0x5d, sb -0x5e); homes are in record order, so in the original the bool's record is made after the inline's
-// `sb`, which no local declared before the read gives (an inline's own result or local would).  No form compiled this pass.
-// OPEN (pass 6, opus): 597/689 (647).  `--frame`: a 1-byte home between teamMass and teams (the same record order).  Tried
-// for the three bool reads: `UInt8 teams; bs.read( &teams ); g_ssTeamsEnabled = teams != 0;` (420/640), and a byte read
-// then a named `bool teams = teamsByte != 0;` (604/644: exact up, layout down; the byte-then-bool record order, but a
-// contortion).  Left: the inline whose bool result is recorded after its byte.
-// OPEN (pass 7, opus): 598/689 (648) with the weapon loop's counter declared before it (`int n; for( n = 0; ..)`, +1/+1,
... (235 more lines: git diff -W 5be98da55 09bd63053 -- src/game/code/ssShippedCSDelegate.cpp)
```

## 24. `HercPlugin::consoleCallback` 0x004a6ae8 (src/game/code/ssHercPlugin.cpp, 15560 bytes, was DIFF)

2026-12-08 18:27, merge 09bd63053.
- HercPlugin::consoleCallback: MATCH, dataDump's third loop has its own counter

```diff
@@ -192,1598 +192,1484 @@ void HercPlugin::endFrame()
 //---------------------------------------------------------------------------------------------
 // loadAllVehicleDefinitions -- shipped 0x004a6938, the "$CreateVehAccessKey" arm's loop.  Walks the all-chassis
 // definition registry (ds:0x00737804, count re-read every pass) and, for every definition that is not
 // restricted and is pilotable, builds a Herc or a Tank from it (key = the definition's, owner client 0),
 // stores it under "vehicles\<display name>.fvh" and reports "<name>: Ok" or "<name>: ERROR" on the global
 // Console.  A flyer definition is skipped; any other kind has nothing to store and reports ERROR.
 //---------------------------------------------------------------------------------------------
 //@WRITTEN 0x004a6938 HercPlugin::loadAllVehicleDefinitions
 void HercPlugin::loadAllVehicleDefinitions()
 {
    VectorPtr<VehicleDefinition *> *definitions = &gSsVehicleDefinitions;       // 0x004a6945
    for( Int32 i = 0; i < definitions->size(); i++ )                            // 0x004a6ace
    {
       VehicleDefinition *definition = (*definitions)[ i ];                     // 0x004a6954
       if( definition->restricted )                                             // 0x004a6964
          continue;
       if( !definition->pilotable0D )                                           // 0x004a696f
          continue;
       Vehicle *vehicle = 0;
       HercDefinition *hercDefinition = dynamic_cast<HercDefinition *>( definition );     // 0x004a6994, RTTI 0x00419f44
       TankDefinition *tankDefinition = dynamic_cast<TankDefinition *>( definition );     // 0x004a69b6, RTTI 0x00419f9c
       FlyerDefinition *flyerDefinition = dynamic_cast<FlyerDefinition *>( definition );  // 0x004a69da, RTTI 0x00419ff4
       if( hercDefinition )
          vehicle = new Herc( hercDefinition->definitionId, 0 );                // 0x004a69e6, 0xd20 B
       else if( tankDefinition )
          vehicle = new Tank( tankDefinition->definitionId, 0 );                // 0x004a6a13, 0xcf0 B
       else if( flyerDefinition )
          continue;                                                             // 0x004a6a3e
       const char *name = SimTagDictionary::getString( manager, definition->displayNameTag );   // 0x004a6a4d
       if( vehicle )                                                            // 0x004a6a54
       {
          char fileName[ 0x100 ];
          sprintf( fileName, "vehicles\\%s.fvh", name );                          // 0x004a6a63, ds:0x006db7ca
          if( vehicle->fileStore( fileName, 0 ) == 0 )                          // 0x004a6a73
             Console->printf( "%s: Ok", name );                                 // ds:0x006db7da
          else
             Console->printf( "%s: ERROR", name );                              // ds:0x006db7e1
          delete vehicle;                                                       // 0x004a6aa7: virtual destructor, flags 3
       }
       else
          Console->printf( "%s: ERROR", name );                                 // 0x004a6ac5, ds:0x006db7eb
    }
 }
 
 //---------------------------------------------------------------------------------------------
 // consoleCallback -- shipped 0x004a6ae8 (Ghidra `gameConsoleCallback`), 4,176 instructions.
 //
 // __fastcall( EAX = this, EDX = console, ECX = id ), argv at [ebp+0x8], argc at [ebp+0xc],
 // `ret 0x8`.  The prologue computes the client manager (getManager(2), [ebp-0xc]) and the server
 // manager (getManager(1), [ebp-0x10]) for every command, then looks "MissionEditor" up in the
 // CLIENT manager (vtable +0x6c, no null test on the manager) and __DynamicCasts a hit to
 // MissionEditor (RTTI 0x004aa8b4) -- and discards the result.  One switch on the id (`cmp edx,0x3b
 // / ja 0x004aa792`, jump table 0x004a6b69, 60 entries).  Every arm that falls out returns NULL
 // (0x004aa792 `xor eax,eax`); the value arms return the +0x24 buffer or a string literal through
 // 0x004aa794.
 //
 // THREE DIFFERENT CONSOLES are printed to, and each arm keeps the one it uses: the `con` argument
 // ([ebp-0x4]), this plugin's own console (`console`, [ebx+0x8]) and the global Console (ds:0x712b34).
 // Four usage strings carry `%o` / `%v` / `%c` conversions with no argument ("getComponentCount(
 // %objectId)"); they are passed exactly as shipped.
 //
 // Every arm is written: no OWED marker remains (r429aa closed the planet-inventory, highlight, visibility, mass-recompute,
 // dumpDamage, dataDump, localNavIgnore and Turret-order arms).
-//
-// OPEN: 2590 of 4286 exact, 4182 layout-blind; 40 of 46 arms the same apart from layout.  Left: setHercOwner
-// and setTurretOwner (468 of 471 each: `( *j )->getId()` temp spilled where the original keeps it in esi; the
-// `( void ) remove;` lines stand in for an unknown extra use that puts `remove` in ebx), cameraLockFocus loop
-// (the original spills the end() `this` temp at the loop test, we do not), dumpDamage/getTerrainHeight (scratch
-// register rotation carried from the arms above).  ssm try: --probe, `if( remove && 0 )`/`( void ) remove` at each
-// loop depth, 4 operator++ forms of SSSetWalk, bool/int/register/declaration-position forms of `remove`,
-// editorObject statement forms, PlayerRep loop forms; no natural form found for the extra `remove` use.
-// Review 2026-11-18 (4): case 39 (cameraLockFocus, 109 of 118): the shipped end() temp is a slot copy of &playerReps; tried `i` declared
-// before/after `on`, `i` hoisted, ++i, `<`, Vector iterator and const pointer forms: all +0.  Case 50 (dumpDamage): the `obj = 0;` before
-// the assignment is what keeps the scratch-register rotation of 49 and 50 (without it 50 loses 20 and 49 loses 30 instructions; the shipped
-// arm has no zero store, so it is a stand-in carried from case 39).  Case 51: `if( !terrain || !terrain->getSurfaceInfo(..) ) return m_text;`
-// gives +13 layout overall but makes the arm itself 6 instructions longer (not committed); static_cast, split declaration, Point2F set/members,
-// dynamic_cast on terrain: no help (ours copies `terrain` twice through the frame before its null test; the shipped arm once).
-// Review 2026-11-18: the two `( void ) remove;` lines are worth 169 layout instructions together (4182 -> 4013 without both);
-// `remove` is one `sete bl` from `argc == 4` in the original, so the extra mention is not in the initialisation.  These two arms
-// and ESBasePlugin's case 19 use SSSetWalk (ssSetWalk.h).  Review 2026-11-18 (2): the walk is an inline class, not SimSetIterator
-// (no call to 0x0059fd64 here) nor a bare SimSet::iterator loop (the copy of the set and the dead select after ++ are shipped);
-// ssm try on its forms (member init, assignment, `++it; return **this`, operator->, if/return, ++ returning *this, no
-// parameter copy), each with and without the `( void ) remove;` lines: none removes the need for them (best 2594/4174).
-// Review 2026-11-18 (3): the 4 bytes short were not a missing local: cloneVehicle's fileName is char[32] (a 16-byte hole after the forceCommandPopup event). With it every aggregate offset equals the original's +12; the 12 are three spilled `( *j )->getId()` temps (cases 23, 24, +1) the original keeps in esi. Removing the two `( void ) remove;` lines: 2590 -> 2455 exact, 4182 -> 4013 layout, so they stay.
-// Review 2026-11-24: the same mechanism as ESBasePlugin::consoleCallback's OPEN note (ssServerCommands.cpp): only the top
-// ~28-31 register candidates of the function, by weight, get ebx/esi/edi, so the 23/24 `( *j )->getId()` temps (shipped in
-// esi, ours spilled) and 39's end() temp (shipped spilled, ours not) are one cut-off, not three arm-local problems.  Frame
-// map: +4 from 24's slot 0x6c, +8 from 23's 0xe8, back to +4 in 39, +12 after 51 (aggregates +12 throughout).  Deleting
-// any one of the 44 other arms leaves 23 and 24 as they are (sweep run), so no single arm holds the difference.
-// OPEN (pass 2, opus): 2959/4286 (4210): sweep d kept, `target`, `planet`, `ownerObject` and `onOff` declared once at the top beside the other function-scope locals (the frame then agrees far better: exact +367) and `if( ( veh = dynamic_cast<Vehicle *>( manager->findObject( argv[1] ) ) ) == 0 )`.  Refused: sweep e (`const char *squad1 = "squad";`, namedstring), sweep f on meaning (it pulls `ev.angle = ..; ssPostCameraEasyEvent( .. );` under `if( argv[3][0] == 'r' .. ) ev.side = 1;`, and the second post under `if( argc > 5 )`: the event would only be posted for a right-hand side / six arguments).
-// OPEN (pass 3, opus): 2701/4286 (4024), unchanged.  The round's "540-byte home between id and target" is a mispairing,
-// not a buffer: the original has nothing between id ([ebp-0x8]) and clientManager ([ebp-0xc]); `target`, `planet` and
-// `ownerObject` each pair with TWO offsets (target -0x228/-0x214, planet -0x1ec/-0x1f8, ownerObject -0x40/-0xbc) and onOff
-// sits at -0x165: in the original each is declared in its arm (setHercOwner stores 0 to [ebp-0x40] right after owner,
-// 0x004a6e80).  With all four in their arms the frame agrees through `owner` and the first difference is `remove` (EBX in
-// the original, below the cut #43 of 127 in ours), but the score falls (2451/4004, frame 2156 against 2140): the cut.
-// Tried for remove's weight: `if( v == 0 ) continue;` in the two j loops (the same output), `bool remove = argc == 4 ?
-// true : false;` (2611/4020), `bool remove = false; if( argc == 4 ) remove = true;` (branches for the sete: 2625/4029,
-// both arms 2618/4037 at 15568 bytes); the shadowing declarations one or a few at a time (all below 4024).
-// OPEN (1.004, opus): 1.004 0x004a8e04: the same code (one member offset); the remove arms are compiled as in the target: no evidence.
-// OPEN (pass 4, opus): frame 2144/2140 (was 2144 with the top 16 bytes off); 2653/4286 (4201), 42 of 46 arms the same apart
-// from layout.  Put right: target, planet, ownerObject and onOff declared in their arms (each where the bytes show it:
-// ownerObject after remove, onOff at its read, planet before componentId/weaponId); ONE function-level `bool remove` for
-// setHercOwner and setTurretOwner (its weight summed: EBX as shipped, no stand-in; +133/+171 on the per-arm body); the PSC
-// lookups as one `( (PlayerPacketStreamClient *) manager->findObject( PlayerPSCId ) )->ssGetControlObject()` (the cast
-// result is the inline's this temporary, after vehicle); getTerrainHeight's `Point2F at( atof( .. ), atof( .. ) )` (the
-// ctor's x, y homes after at: +57); violate's `Vehicle *veh = ..; if( veh == 0 )`; the MissionEditor lookup as Tribes'
-// `if( SimObject *editorObject = .. )`.  Every slot now pairs except three cut temporaries: the `( *j )->getId()` result in
-// the else branch of the two j loops (lines ~374/468: ESI in the original, #44/#45 of 127 below the cut in ours at 0.16) and
-// cameraLockFocus' end() `this` temporary (homed at [ebp-0x2cc] in the original, a register candidate in ours): the shipped
-// table ranks those differently (a tie order or one candidate fewer above); arm 50's `obj = 0;` still carries the scratch
-// rotation.  Tried (no gain): `if( v == 0 ) continue;` in both j loops (same output), `if( v != 0 && remove ) .. else if( v
-// != 0 )` (-15), `remove` as Int32/int (-8), `editor` dropped with the cast as a statement (4158), `SimObject *editorObject =
-// ..; if( editorObject != 0 )` (clientManager then takes ESI: wrong), dumpDamage's `SimObject *obj = manager->findObject(..)`
-// (-41).  `ssm alloc --solve` ranks by the exact score, which here follows frame shifts (its best: "editorObject/clientManager
-// must not be a candidate", both at a higher distance).
-// OPEN (pass 5, the cut): 127 table entries, made in this order: 75 values assigned in loops (arm order), then this, con, id,
-// argc, argv, .. (the 52nd record of the list is the last with an entry).  A table rewrite under the debugger (the two j-loop
-// else-branch `( *j )->getId()` results, creation c13/c40 at 0.156, into the 0.234 tie group; cameraLockFocus' end() `this`
... (1481 more lines: git diff -W 5be98da55 09bd63053 -- src/game/code/ssHercPlugin.cpp)
```

## 25. `ESBasePlugin::consoleCallback` 0x004b16a4 (src/game/code/ssServerCommands.cpp, 49000 bytes, was DIFF)

2026-12-08 18:27, merge 09bd63053.
- ESBasePlugin::consoleCallback: MATCH, inlines applied to PlayerManager::get's result

```diff
@@ -614,4060 +614,3934 @@ void ESBasePlugin::startFrame()
 //@WRITTEN 0x004b1580 ESBasePlugin::endFrame
 void ESBasePlugin::endFrame()
 {
    if( Console->getBoolVariable( "ConsoleWorld::DisplayFPS", false ) )
    {
       if( sSeeded == 0 )
       {
          sEpoch = GetTickCount();
          sSeeded++;
       }
 
       DWORD now     = GetTickCount();
       DWORD elapsed = now - sEpoch;
 
       sFrames++;
       sEmitted  += Console->getIntVariable( "GFXMetrics::EmittedPolys",  0 );
       sRendered += Console->getIntVariable( "GFXMetrics::RenderedPolys", 0 );
 
       if( elapsed > 2000 && sFrames > 0 )
       {
          // `elapsed` is unsigned, so the conversion goes through a 64-bit intermediate (`fild QWORD`);
          // the 0.001 is a long double literal (`fld TBYTE ; fmulp`).  Milliseconds to seconds.
          float seconds = elapsed * FPS_MS_TO_SECONDS;
          float fps     = sFrames / seconds;
 
          Console->printf( "%1.2f sec. sample, avg fps: %3.2f, avg emitted: %d, avg rendered: %d",
                           seconds, fps, sEmitted / sFrames, sRendered / sFrames );
 
          // One `xor eax,eax` and three stores of the same register: a chained assignment.
          sFrames = sEmitted = sRendered = 0;
          sEpoch  = now;
       }
    }
 }
 
 //---------------------------------------------------------------------------------------------
 // consoleCallback -- shipped 0x004b16a4 (`createServerConsoleCallback`), 12,410 instructions.
 //
 // One switch on the registered id (jump table 0x004b17e9, 172 entries, `cmp edx,0xab / ja exit`).
 // Every arm that falls out returns the shared "true" (0x004bd5be, ds:0x6e0373).  The prologue
 // computes, for every command, the two worlds' managers and three PlayerManagers (shipped id 0x273;
 // this tree's PlayerManagerId): [ebp-0x10] client manager (getManager(2)), [ebp-0x14] server
 // manager (getManager(1)), [ebp-0x18] the PlayerManager of the plugin's own +0x04 manager (read
 // with NO null test), [ebp-0x24] the client's, [ebp-0x30] the server's.  Usage messages go to the
 // global Console (ds:0x712b34), not the console argument.  RTTI descriptors: 0x004026b4 SimObject,
 // 0x00402718 SimSet, 0x004267e4 PlayerManager.
-//
-// OPEN (frame 4 smaller than shipped: ours add esp,-0xa3c against -0xa40; --arms: 2 the same, 157 the same apart from layout, 6 differ):
-//  - Review 2026-11-24 (the mechanism): Borland gives ebx/esi/edi only to the top ~28-31 register candidates of a FUNCTION,
-//    ranked by weight (uses, x loop depth), ties to the earlier one; the count grows slowly with the number of candidates (toy
-//    switch of N one-loop arms: 28 counters in registers for N = 40..120, 31 for N = 200..300; 20 three-use counters outrank
-//    60 one-use ones).  So 19, 62 and 105 are one problem: in ours 19's `*it` temp, 105's `i` and 62's `objA` are inside the
-//    cut and 62's objB / operator[] index copy outside; shipped the reverse (one register-allocated candidate fewer).
-//    Frame map (every arm's [ebp-N], ours against shipped): identical up to case 19 and +4 from there, aggregates +4 from the
-//    start; no arm shows scalar sharing; slot ORDER differs inside 22, 32, 35, 36, 41-44, 48, 49, 62-64, 81-83, 91, 101,
-//    160, 165, 166 (in 35/22 the shipped `reps` slot precedes the PlayerManager lookup temps and the cast result sits after
-//    them: an inline with a local `pm` reproduces that order (+4 exact) but no existing inline does it; PlayerManager::get
-//    with a local breaks 30 arms).  What flips 19 (and 105) as shipped, all tested: deleting GetLeader's loop, fadeEvent,
-//    isGroupDestroyed or objectsWithinRadius (of 163 one-arm deletions only these four), GetLeader's loop as `if( *walk ) do
-//    .. while( ++walk )` (changes arm 76), nested `if( targetId ) if( .. != targetId )` in fadeEvent (19 fixed, 35 then takes
-//    esi: 9471 exact); adding a loop or locals before 19 also flips it but loses case 26's strength reduction.  Inert (+0,
-//    identical object): 9 forms of SSSetWalk (prefix/postfix ++, next(), const operator*, operator->, conversion, init(),
-//    cmp order, cast 0), for/while/decl-before/no-braces loop forms, `continue` against if-blocks in 35/106, if-block
-//    nesting in 62, `&&` -> nested ifs at 25 other sites; --probe: no hit (best -9).
-//    So the shipped function has candidates of other weights than ours in one of those arms; it is not in arm 19.
-//  - Review 2026-11-18 (3): the missing 4 bytes are not an empty slot.  Every scalar from case 19 on is 4 higher in the original, and the
-//    first difference is case 19 itself: the shipped arm keeps its `*it` temp at [ebp-0x15c] (the by-value `out` at 0x160), ours keeps it in ebx
-//    (`out` at 0x15c).  Case 20 then takes 0x164/0x168 against our 0x160/0x164, and so on.  Something reads and writes that slot, so an unused
-//    local is a stand-in for it: one placed before case 19 shifts the frame to 48968 bytes (shipped 49000) and lifts the score to 9979, but the
-//    32 bytes that remain are this arm and arm 20 still keeping the temp in a register.  Not committed.
-//  - case 19 (damage): the shipped code keeps the `*it` temp of the dynamic_cast in a frame slot; ours puts it in
-//    ebx (arm 20, identical source, gets the slot, as shipped).  Not a property of the arm: the choice depends on
-//    the other arms.  Deleting every arm after 20 gives both arms ebx; deleting only GetLeader's SSSetWalk loop
-//    (about a dozen inline temporaries) gives both the slot, as shipped; deleting other early arms changes nothing.
-//    An earlier note said a never-read local in the arm fixed it: it does not.  One extra never-read local
-//    ANYWHERE in the function (tried before each of the 148 arms) gives 10380/12516 by fixing arms 128, 140 and
-//    171, never arm 19; so the original most likely has one more local somewhere than this source, of a kind
-//    that leaves no code.  The walk's own form is not it: seven forms of SSSetWalk (ssSetWalk.h) leave the function
-//    within one instruction and case 19 unchanged.  Tried in the arm: `out` dropped, a used `SimManager *` local, `Damage *`/`ESDamage &`
-//    locals, `Damage::` qualified call, nested ifs, `!vehicle ||` continue, iterator hoisted, obj local,
-//    `== true`, (void) mentions, probe of every local.  This arm alone is 24 bytes, so every later jump label
-//    differs in the exact score.
-//  - case 62 (getGroupDistance): objA lives in a slot and objB in edi as shipped, ours has objA in esi.  Shipped: j in ebx, the
-//    operator[] by-value copy of j in esi (`mov esi,ebx`), objB in edi; ours spills that copy.  Tried (all +0): objA and/or objB
-//    as direct `( *setA )[i]` uses, objA/objB/i/j declared before their loops, `int i; for( i`, a `same = objA` copy.
-//  - case 105 (isGroupDestroyed): shipped keeps the loop counter in a slot and obj in ebx; ours the reverse.  Tried (all +0):
-//    (void) obj / (void) i inside the loop, `int i; for( i`, obj declared apart from its assignment, UInt32/unsigned/short counter,
-//    `i != argc`, `argc > i`, `++i`, `i <= argc - 1`; a function-wide shared `int i` for all 17 `for( int i` loops (-383).
-//    A never-read local copy of obj in this arm raises layout by 13 but only by shifting the frame 4 (the missing slot): not committed.
-//  - the missing 4-byte slot: an unused local placed anywhere before case 62 fixes cases 128, 140 and 171 completely (their only
-//    difference is the shifted frame), so the frame gap and those three arms are all case 19's spilled `*it` temp.
-//  - the shared arm (case 1,13,24,70...) differs only in the jump-table bytes after its `ret 0x8` (data read as code), not in code.
-//  - cases 54/55/56 differ only in the callee address (ssSetNameInList is LOST in ssOrderList.cpp).
 static const char *sRedbookName = "redbook";                                    // ds:0x006dd210, cdAudioNew's CDAudio name
 
-// OPEN (pass 2, opus): 10893/12765 (12612): sweep d kept (the set-to-object distance loop's last test as `if( len >= best ) continue; best = len;` like the continues above it, and `if( ( shape = dynamic_cast<StaticShape *>( obj ) ) != 0 )`).  Refused: sweep e (two messages moved into named char arrays: namedstring, exact -800), sweep f (a scope block around setViewportFlags and `int allCompleted = 1` for the bool: on top of d it loses, 9759/12593).  No hand work this pass.
-// OPEN (pass 3, opus): 10893/12765 (12612), unchanged.  The round's "12-byte home (a Point3F) between normalize and pm"
-// in setDropPodParams is a mispairing: the arm's slots are all there, pm and reps are swapped: the original puts
-// &pm->playerReps at [ebp-0x278] (before get()'s two <temp>s at -0x27c/-0x280) and the __DynamicCast result at -0x284,
-// ours pm at -0x278 and reps at -0x284, so the original's record for the vector comes first and the manager's after the
-// inline's temporaries.  Tried: `Vector<PlayerRep *> &reps = PlayerManager::get( manager )->playerReps;` with no pm
-// (9249/12542: the frame 4 smaller, the result not homed).  Left: the form that records the vector before pm.
-// OPEN (1.004, opus): 1.004 0x004b3a84 adds a 173rd case (its findObject, atoi and bool all homed: below the cut) and a header's struct initialiser that stores six floats where the target stores three; arms 19, 62 and 105 compile as in the target: no evidence.
-// OPEN (pass 4, opus): frame 4 short as before (48984 bytes against 49000); 11045/12765 (12612).  Slots put right by
-// declaration order: the six getKills-style arms' `PlayerRep *rep;` before `Int32 n = atoi( .. )` (the original's rep slot
-// precedes n and atoi's argument temp: +61), setWindowPos' screen limits as one `Point2I maxPos` (x below y: +6),
-// `( (ActionCoordinator *) ssPdFindHudObject( manager ) )->getFadeKey()` (the cast result is the accessor's this temp,
-// after fadeKey: +5), randomInt/randomFloat's `top = max( atoi( argv[2] ) + 1, lo )` / `max( (float) atof( argv[2] ), lo
-// + 0.001f )` (max's reference arguments are the hi/least temporaries after top: +15), the DirectDraw arm's `HRESULT hr`
-// before dd (+42), the two registry arms' `char value[ 0x400 ]` before `Registry reg` (+17), FPU_setCW's `Int32
-// controlWord` (sscanf's %x target, at [ebp-0x9a4]: +2).  Still apart: randomInt/randomFloat's `r` (the original's first
-// record of the arm, before lo; `Int32 r;` / `int r;` first and assigned later: -6), the pm/reps pairs (above), case 49's
-// shape reload (`StaticShape *shape = dynamic_cast<..>( obj ); if( shape != 0 )` -125: the frame moves), and the cut arms
-// 19/62/105 (above).  Arm 170 is not a difference: its first instruction (`mov edx,0x6ddd27`) is read as jump-table data.
-// OPEN (pass 5, opus): 11045/12765 (12612); `--arms`: only 49, 62, 105 (and 170's data) differ.  `--table`: 127 entries,
-// 126 from the loop pass (`this`, argc, argv .. have none); the cut at #30 (len c63, 0.13).  Arm 62: objA c56 0.14 #25
-// (ESI), j c58 EBX, objB c61 0.09 #70 and its operator[] index copy c60 0.09 #69 out.  Arm 105: i c104 0.41 #3, obj c108
-// #11.  `--rewrite`: 'c61@24,c60@24' 9671/12633 (48996 B); with `c56@40` 10188/12607; '-c56' 9691/12568; 'c104@40'
-// 9953/12518; 'c61@24,c60@24,c104@40' 9710/12599; 'c61@24,c60@24,c104@40,c56@41' 11644/12659, 49004 B (the best: objB
... (3948 more lines: git diff -W 5be98da55 09bd63053 -- src/game/code/ssServerCommands.cpp)
```

## 26. `SimGui::HudMapView::buildMapObjectList` 0x00510c04 (src/game/code/ssMapViewSave.cpp, 3864 bytes, was DIFF)

2026-12-08 18:27, merge 09bd63053.
- buildMapObjectList: MATCH, the squad cast on the lookup and the range test as a continue
- buildMapObjectList: the contact distance as the engine's m_dist (700/885)

```diff
@@ -613,237 +613,184 @@ void HudMapView::findNearestContainerForTask(Vehicle *task)
 // The map-to-world conversion (the inverse of ssMapPointFromWorld), inlined by the object-list query box: the origin plus eight world units a map unit.
 static inline Point2F ssWorldPointFromMap(Point2F map, Point2F origin)
 {
    Point2F world = map;
    world.x *= 8.0f;
    world.y *= 8.0f;
    world.x += origin.x;
    world.y = origin.y - world.y;
    return world;
 }
 
-// The offset of one map point from another.
-static inline Point2F ssMapOffset(Point2F point, const Point2F &origin)
-{
-   point.x -= origin.x;
-   point.y -= origin.y;
-   return point;
-}
-
-static inline float ssMapDistance(Point2F delta)
-{
-   return m_sqrt(delta.x * delta.x + delta.y * delta.y);
-}
-
 // 0x00510c04, 3,842 B.  Ghidra: buildMapObjectList.  Rebuilds the map's icon list (called from onPreRender every refresh and from onAdd):
 //   * the squad: the local player's control object (or, in a loaded save game, the four squad objects) become icons, each with its sensor range, and the
 //     sensor contacts each one tracks become icons of their own when they lie within that range;
 //   * the world: every container in the map's bounds that is not a sensor-visible vehicle is an icon too (the cheat switch or the team rules decide
 //     which vehicles), markers carry their own team and name;
 //   * the list is sorted for drawing, the previously selected icon is re-found by owner, and the label placement is rerun.
 // The object types the map lists as sensor contacts (bits 15, 21, 23 and 25), tested on a blip's flags at
 // 0x0051125d and on a container object's type in the world pass.
 #define SS_MAP_CONTACT_OBJECT_TYPES  0x02a08000UL
 
-// OPEN: 687 of 914, layout-blind 868.  Three things differ.  (1) The shipped `list[ i ]->getType() & mask` (three tests) spills the address of the BitSet32
-// (`add eax,0x48; mov [esp],eax; mov edx,[esp]; mov ecx,[edx]; mov [esp],ecx`); ours copies it without the spill.  `list[ i ]->type & mask` and a
-// `const BitSet32 &` local fold the test to `test [eax],mask`; static_cast<SimObject *>, mask(), by-value and by-reference free inlines, an explicit
-// BitSet32 copy constructor and a non-const getType() change nothing.  (2) The squad site's `sensorRecord.isDisabled()` is read twice by the shipped
-// code and CSE'd into edi by ours; a `(void) found;` just before `name = ...getDisplayName` (found stays live) removes that (687 -> 726, 868 -> 879) and
-// the original has no natural use of found there that I found.  (3) The cast's vtable temp is edx in the shipped code, eax in ours (assignment-expression,
-// direct cast, found declared in the loop, a separate contact variable: no).  --probe at the end of the function and (void) of every local at two places found only (2).
-// The shipped frame is 12 bytes larger than ours: the three spilled BitSet32 addresses of (1), so (1)-(3) are one register-budget cause (the
-// shipped function has one more register candidate live through the squad loop).  `!= 0`, (UInt32)/(int) masks, getType().test(): no change.
-// OPEN (pass 2, opus): unchanged (687/914, 868 layout); read the diff only, not reached with variants.
-// OPEN (pass 3, opus): 687/914 (868), 3820 bytes against 3864, unchanged.  Sweep d refused: it tests `!(dynamic_cast<ESNavMarker *>(list[i]))` after already casting into `marker`, a second __DynamicCast call the original does not make (--flow counts the casts equal today); 727/880 but 3876 bytes.  `if ((marker = dynamic_cast<..>(list[i])) == 0 || ..)` and the same for the StaticShape test: worse (842-856).  --flow: the original computes `squadObject->sensorRecord` (cast + 0xaa0) twice at 0x00510fea/0x00510ff1 where ours (line ~1147) keeps it.
-// OPEN (pass 4, opus): 687/914 (868).  `alloc --scratch` #43: the squad cast's vptr EAX against EDX, one request more in the
-// original after `mov edi,eax` (found).  Tried: the cast on the findObject call itself with no `found` (410/822), `Vehicle
-// *squadObject;` declared with found/name at the top in each order (the same code as now, or 529/868 with the loop's
-// assignment).
-// OPEN (pass 5, opus): 596/914 (879), 3836 bytes.  The contacts loop's `float distance = ssMapDistance( .. );` (868 -> 879;
-// the frame now differs only after it: `--frame` says ours homes `contacts`, an evicted candidate, where the original has
-// no record).  Tried singly: the sweep's `Int32 objectId = contacts[c].objectId;` + `UInt32 teamMask = icon.teamMask;` (679/881
-// but a `mov eax,..; mov edx,eax` copy at each: not the original), `SSSensorBlip &blip = contacts[c];` (622/829), `SimTime now
-// = manager->getCurrentTime();` (557/862), `squadObject->sensorRecord.contacts` re-read in the loop (325/775).
-// OPEN (pass 6, opus): 596/914 (879), not compiled this pass (the round's budget went to the frame leads below it);
-// the verdict is pass 5's (`contacts` evicted and homed in ours, no record in the original: a register there).
-// OPEN (1.004, opus): 1.004 0x0051309c: the same code (two member offsets 8 further, the constant pool 4 further): no evidence.
-// OPEN (sweep j, 2026-12-02): a locator: `float sensorRange = stored.sensorRange; if (distance <= sensorRange)` in the
-// contacts loop (or `= icon.sensorRange`) gives 745/914 (883) at 3864 bytes, the original's size; hoisted before the loop
-// 585/881.  Not the source: ours then copies the float before the `fcomp` (four instructions the original lacks).  It is
-// one more entry made in the loop: the cut.  Not yet worked with `alloc --table` / `--propose` / `--rewrite`.
-// OPEN (pass 7, opus): 601/914 (883), 3848 bytes: the last loop's own counter `for (Int32 j = 0; j < m_icons.size(); ++j)`
-// (599/879 -> 601/883).  PROVEN: with `if (ssMapDistance(ssMapOffset(icon.mapPosition, stored.mapPosition)) <=
-// stored.sensorRange)` (no `distance` local: the original compares the call's result on the FPU stack) `alloc --rewrite
-// 'pad@28,pad@28,pad@28'` gives 911/914 at 3864 bytes, one hunk (the squad cast's vptr EDX in the original, EAX in ours):
-// the original has THREE MORE ENTRIES of prio > 8 (or = 8 made earlier) above the three getType() temporaries (c29, c31,
-// c35, 2 loop uses each), which it homes.  Tried (each with and without the inlined distance): the list loop's own counter
-// `for (Int32 k ..)` (787, far worse), the squad loop's own `for (Int32 i = 0; i < 4; ++i)` with `Int32 i;` before the list
-// loop (787-789), `SimObject *contact = worldManager->findObject(..)` in the contacts loop (819-824), `const char
-// *markerName` / `marker->nameString` direct (876-882), `SimObject *obj = list[i];` (864-869, rereads lost),
-// `contacts[c].objectFlags.test(..)` as UInt8/bool/plain (the same code: no entry added); the climb (gatenest .. onceuse,
-// splitvar, mergevar) found only the `Int32 objectId = contacts[c].objectId;` locator (884).
 //@WRITTEN 0x00510c04 SimGui::HudMapView::buildMapObjectList
 void HudMapView::buildMapObjectList()
 {
    sMapCheatEnabled = Console->getBoolVariable("Gui::MapCheat", false);
    SimManager *worldManager = SimGame::get()->getManager(!gCampaignRoster.saveGameLoaded ? SimGame::CLIENT : SimGame::SERVER);
    SimContainer *root = static_cast<SimContainer *>(worldManager->findObject(SimRootContainerId));
    m_contactLabelBucketMode = false;
    m_iconPointers.clear();
    Vector<Icon> previousIcons;
    collectActiveMapRecords(previousIcons);
    bool hadSelection = m_selectedMapIcon != 0;
    Icon selected;
    if (hadSelection)
       selected = *m_selectedMapIcon;
    m_icons.setSize(0);
    UInt32 viewerTeam = 0;
    PlayerPacketStreamClient *psc = dynamic_cast<PlayerPacketStreamClient *>(manager->findObject(PlayerPSCId));
    Vehicle *controlObject = psc->ssGetControlObject();
    Icon icon;
    Int32 i;
    SimObject *found;
    const char *name;
    // ds:0x006f1bd0 the four map-visible squad objects (the player first), ds:0x006f1be0 the world time of the previous squad
    // sensor refresh: function statics, their strings pooled after "Gui::MapCheat".
    static const char *sMapSquadObjectNames[4] =
       { "playerSquad\\player", "playerSquad\\squadmate1", "playerSquad\\squadmate2", "playerSquad\\squadmate3" };
    static SimTime sMapPreviousSensorTime = 0;
    for (i = 0; i < 4; ++i) {
-      found = worldManager->findObject(sMapSquadObjectNames[i]);
-      Vehicle *squadObject = dynamic_cast<Vehicle *>(found);
+      Vehicle *squadObject = dynamic_cast<Vehicle *>(worldManager->findObject(sMapSquadObjectNames[i]));
       if (i == 0) {
          if (gCampaignRoster.saveGameLoaded && !squadObject)
             continue;
          if (!controlObject)
             continue;
       }
       else if (!squadObject || !gCampaignRoster.saveGameLoaded)
          continue;
       getContactScreenPosition(&icon, !gCampaignRoster.saveGameLoaded ? controlObject : squadObject, i);
       if (icon.mapFilterFlags & SSDestroyedVehicleObjectType)
          continue;
       if (findMapRecordByOwner(icon.ownerObjectId))
          removeMapRecordByOwner(icon.ownerObjectId);
       bool sensorActive;
       if (i == 0) {
          viewerTeam = icon.teamMask;
... (123 more lines: git diff -W 5be98da55 09bd63053 -- src/game/code/ssMapViewSave.cpp)
```

## 27. `SSAiTaskOwner::computeDistanceToContainerBounds` 0x00428cd4 (src/game/code/aiManeuverFiring.cpp, 856 bytes, was DIFF)

2026-12-08 17:54, merge 5be98da55.
- SSAiTaskOwner::computeDistanceToContainerBounds: MATCH as a member over the hit's SimObject

```diff
@@ -1577,292 +1577,262 @@ void ssAiUpdateAiCooldownAndRangeB( void *t, float dt )
 //---------------------------------------------------------------------------------------------
 // 0x004288b8  updateAiCooldownAndRange    1028 B, 334 instructions, ret 0x4 at 0x00428cb9.
 //
 // __fastcall( EAX = this, [ebp+0x8] = float dt ), `ret 0x4`.  Index 3 of the root's jump table.
 //
 // *** ITS `ret 0x4` CLEANS A PARAMETER THE BODY NEVER READS. ***  Nothing in these 334
 // instructions touches [ebp+0x8].  It is kept in the signature because the shipped function
 // declares it -- the stack slot is cleaned on return -- and because the caller pushes it
 // (0x0042b35a).  A one-argument signature here would leave the shipped call site pushing a word
 // nobody removes.
 //
 // The head through 0x00428a3c is the same code as 0x00428444's head; the body from 0x00428a3d
 // shares nothing with it.  Read independently, against this function's own float pool at
 // ds:0x00428cbc.
 //---------------------------------------------------------------------------------------------
 //@WRITTEN 0x004288b8 ssAiUpdateAiCooldownAndRange
 void ssAiUpdateAiCooldownAndRange( void *t, float /* pushed at 0x0042b35a, never read */ )
 {
    SSAiTaskOwner *task = (SSAiTaskOwner *) t;
    task->stamps.abortRun = 0;                                       // 0x004288c3
 
    if( task->stamps.cooling )
    {
       if( !( task->profile.owner->getManager()->getCurrentTime() - task->stamps.coolStamp < 2.0f ) )
       {
          task->stamps.cooling = 0;
       }
       else
       {
          task->throttle = 0.0f;
          task->steer    = 0.0f;
          return;
       }
    }
 
    // Drop the alternate goal once the owner has passed it.
    if( task->nav.useAltGoal )
    {
       Point3F fwd;
       task->profile.owner->transform.getRow( 1, &fwd );
       if( task->stamps.reverse )
          fwd *= -1.0f;
 
       Point3F d = task->nav.altGoal;
       d -= task->profile.owner->transform.p;
 
       if( !( m_dot( fwd, d ) > 0.0f ) )
       {
          task->nav.useAltGoal = 0;
          ssAiUpdateDistanceToOwner( task );
       }
    }
 
    // 0x004289b8.
    float speed, stopDist;
    ssAiGetOwnerSpeedAndClosingRate( task, &speed, &stopDist );       // 0x004289c0
 
    // 0x004289c5.  The range push, identical in shape to 0x00428550.
    if( !task->nav.useAltGoal )
    {
       if( !( task->nav.goalDistance > stopDist &&                 // 0x004289cc
              task->nav.goalDistance > task->nav.arriveRadius ) )   // 0x004289da
       {
          // types.h IsZero( RealF ) on the target's speed, materialised (setb ; and ; test).
          if( task->stamps.mode != 2 ||                          // 0x004289e8 cmp 2 ; jne
              IsZero( (float) m_Point3F_lenf(                     // 0x004289f7
                         (const Point3F *) &task->targetBlock.target->lVelocity ) ) )   // 0x00428a15
          {
             task->approach.approachDistance = task->nav.goalDistance; // 0x00428a19
             task->approach.approachGainBits = task->throttleBits;    // 0x00428a2b, an INTEGER move
             ssAiPushPreviousTaskTarget( task, 4, 1 );                // 0x00428a33
             return;                                              // 0x00428a38 -> 0x00428cb3
          }
       }
    }
 
    // ==========================================================================================
    // 0x00428a3d.  THE BODY, AND IT SHARES NOTHING WITH 0x004285c8 ONWARDS.  No [t+0xb5] gate.
    // ==========================================================================================
    if( task->planApproachWithLineOfSight( stopDist ) )          // 0x00428a42
    {
       // ---- 0x00428a4f.  LINE OF SIGHT.  Either shoot, or steer. ----
       if( task->scan.scanFlags.test( ScanForwardLineOfSight ) )  // 0x00428a4f
       {
          ssAiScanForFiringOpportunity( task );                          // 0x00428a62
          return;                                                    // 0x00428a67
       }
 
       // 0x00428a6c.  The steering magnitude: (stopDistance + 10) over the steer block's divisor,
       // capped at 1.  NOTE 10.0f is unique to this function's pool (ds:0x00428ccc).
       float u = ( stopDist + 1e+01f )
                 / task->scan.nearestHit->distance;
       u = ( u < 1.0f ) ? u : 1.0f; // 0x00428a81, jae
 
       // 0x00428a9d.  THE THREE-WAY ON THE STEER FLAGS.  Bit 0 turns one way, bit 1 the other, and
       // with neither set the direction comes from a full rotation of [t+0x12c] into the owner's frame.
       if( task->scan.scanFlags.test( ScanLeftBlocked ) )
       {
          task->steer = -u;                                // 0x00428aae
       }
       else if( task->scan.scanFlags.test( ScanRightBlocked ) )  // 0x00428ab8
       {
          task->steer = u;                                 // 0x00428ac9, an INTEGER move
                                                                      //   of a value that reached the
                                                                      //   frame from the FPU; a float
                                                                      //   store is bit-identical here
       }
       else
       {
          // Which side the struck surface faces, in the owner's frame.
          Point3F out;
          m_mul( task->scan.hitCentre.normal, (RMat3F) task->profile.owner->getInvTransform(), &out );
          task->steer = ( out.x <= 0.0f ) ? u : -u;
       }
 
       // 0x00428b1d.
       {
          float v = task->steer;                           // an INTEGER reload
          task->steer =                                    // 0x00428b23 .. 0x00428b52
... (193 more lines: git diff -W 7ea69efe2 5be98da55 -- src/game/code/aiManeuverFiring.cpp)
```

## 28. `WeaponArray::processQuery` 0x00497b04 (src/game/code/ssWeaponArray.cpp, 190 bytes, was DIFF)

2026-12-08 17:54, merge 5be98da55.
- WeaponArray::processQuery: MATCH through HardPoint::getCollisionImage()

```diff
@@ -1400,117 +1400,83 @@ bool WeaponArray::processEvent( const SimEvent *ev )
 // 0x00497b04 WeaponArray::processQuery, 190 B, read whole (PK0316).  Three queries:
 //   0x402  SimRenderQueryImageType: every mounted item answers it first (its vtable +0x24), then
 //          the query falls through to the default -- SimObject::processQuery 0x0058e1ec.
 //   0x407  SimCollisionImageQueryType: each slot's WeaponCollisionImage (+0xd0) gets the mount's
 //          world transform copied into its transform (+0xe0, `rep movsd` 13 dwords) and is
 //          appended to the query's image list; answered true.
 //   0x492  [q+0x4] mount, [q+0x8] item, &[q+0xc] the displaced item: putMountedItem's answer.
 // The item walk in the 0x402 arm indexes the array directly (no count test inside the loop).
 // The 0x492 query's record: [q+0x4] the mount, [q+0x8] the item to mount, [q+0xc] the displaced item's out slot.
 struct SSWeaponArrayMountQuery : public SimQuery
 {
    Int32 mount;       // +0x04
    void *item;        // +0x08
    void *displaced;   // +0x0c
 };
 
-// OPEN (pass 6, opus): colouring: every candidate has the original's register (alloc --against); not a colouring difference.
-// OPEN (scheduler, 2026-12-02): an emission order: the original forms `&slot->image` (add esi,0xd0) before loading
-// cq->count; tried an image local (70), `cq->image[ cq->count++ ]` (71).
 //@WRITTEN 0x00497b04 WeaponArray::processQuery
-// OPEN: 72/75 (layout 72). Collision-image loop: original adds 0xd0 to the slot pointer before loading cq->count; ours loads the count first, and the loop bound goes through edx (ours eax). ssm try: count++ inside the index, &mounts[i].image, a named image local, pre-increment: same or worse.
-// OPEN (pass 3, opus): 72/75.  --flow: the same computation and blocks; its phi(0, [edx+8]) line is kuna reading
-// the upper bits of EAX at `mov al,1` (which register held the loop bound), not a source difference.  Tried (grid):
-// `cq->image[ cq->count++ ] = &slot->image;` with slot as pointer, reference or `mounts[ i ]` at each use (71, 47),
-// static_cast for the query; --shapes --climb --beam 3: nothing.
-// OPEN (pass 2, opus): 72/75.  Tried alone, no change: `= (SimCollisionImage *) &slot->image`, `= &( slot->image )`,
-// `*( cq->image + cq->count ) = ..`, `++cq->count`, `HardPoint &slot = mounts[ i ];`; worse: `cq->count += 1`, an image
-// pointer or reference local carrying the transform store (48/59), `&mounts[ i ].mount` for `&slot->mount`.
-// OPEN (pass 4, opus): 72/75.  Read from the bytes first, the same switch, loops and calls as ours; the original forms
-// `&slot->image` in slot's own register (`add esi,0xd0`) BEFORE loading cq->count, so the loop bound then takes EDX.  Tried:
-// `SimCollisionImage *image = &slot->image; cq->image[ cq->count ] = image;` (70: the order right, image in EAX, every scratch
-// register one place on), the same with `[ cq->count++ ]`, image declared before the transform copy, `HardPoint &slot` with
-// image (70), `int n = cq->count;` (72), `cq->count = cq->count + 1` (72), a named `const TMat3F *transform` (71 layout).
-// `alloc --solve` on the image form: "no change of priorities improves on the code": the difference is evaluation order.
-// OPEN (pass 5, opus): 72/75; --scratch: request #15 (the loop bound, ours EAX, the original EDX): "one request more since
-// the restart at `add esi,0xd0`": the same requests in another order: ours loads cq->count (#13) before forming &slot->image
-// (#14, {ESI}, a restart), the original forms it first, so count takes EAX after the restart and the bound EDX.  The RHS
-// is evaluated before the index; no source form found that does that with the address in slot's ESI (see pass 4).
-// OPEN (pass 7, opus): order: 0x00497b6d: emission (reference/BCC32-ALLOCATOR.md's table); not a call, so rule 1 only by
-// analogy: the original's right side (`&slot->image`, key 0x40) goes before an index whose address needs a register, so its
-// left side needs less than ours or its right more; every form of either named in passes 2-5 already ran; nothing new run.
-// OPEN (pass 8, opus): `diff --unscheduled`: hunk 1 emission; `live --scope`: the for body's end label `*` (a candidate),
-// but `--shapes unwrapblock,bodydecl,forscope,wrapblock --climb` changes no output: not the label.  `alloc --scratch`: #15
-// (the bound, ours EAX) "one request more since the restart at add esi,0xd0".  Every assignment form keeps the LHS index
-// load first, even a `?:` right side (`slot ? &slot->image : 0`, 63): bcc32 evaluates the store's address before its value
-// whatever the keys, so the original's value was computed by an earlier construct.  Tried: `&mounts[ i ].image` (48),
-// both statements through `mounts[ i ]` (47), `SimCollisionImage **dst = cq->image + cq->count` (62), `cq->count =
-// cq->count + 1` (72), a static inline adder `q->image[ q->count++ ] = image` as a diagnostic (60, its query copy), a
-// `HardPoint::getImage()` inline as the right side (72, the same code), --probe (no hit).
 bool WeaponArray::processQuery( SimQuery *q )
 {
    switch( q->type )                                           // 0x00497b0c..0x00497b1f
    {
       case SS_QUERY_WEAPON_ARRAY_492:                                              // 0x00497b25
       {
          SSWeaponArrayMountQuery *mq = (SSWeaponArrayMountQuery *) q;
          return ssWeaponArrayPutMountedItem( this, mq->mount, mq->item, &mq->displaced );   // 0x00497b33
       }
       case SimCollisionImageQueryType:                                              // 0x00497b3d
       {
          SimCollisionImageQuery *cq = (SimCollisionImageQuery *) q;
          for( Int32 i = 0; i < mounts.size(); i++ )            // 0x00497b7e..0x00497b83
          {
-            HardPoint *slot = &mounts[ i ];
-            slot->image.transform = *ssGetMountWorldTransform( &slot->mount );   // 0x00497b55 / 0x00497b69
-            cq->image[ cq->count ] = &slot->image;             // 0x00497b6d..0x00497b76
+            cq->image[ cq->count ] = mounts[ i ].getCollisionImage();   // 0x00497b55..0x00497b76
             cq->count++;                                       // 0x00497b7a
          }
          break;                                                // 0x00497b81 jmp 0x00497bbb: the `return true` below
       }
       case SimRenderQueryImageType:                                              // 0x00497b87
       {
          for( Int32 i = 0; i < mounts.size(); i++ )            // 0x00497ba9..0x00497bae
          {
-            SimObject *item = *(SimObject **) ( (UInt8 *) &mounts[ i ] + 0xc8 );   // 0x00497b96
+            Weapon *item = mounts[ i ].mount.shippedWeapon;    // 0x00497b96
             if( item )                                         // 0x00497b9d
                item->processQuery( q );                        // 0x00497ba5  [vtbl+0x24]
          }
       }                                                        // falls into the default call
       default:
          return SimObject::processQuery( q );                  // 0x00497bb0..0x00497bb5  0x0058e1ec
    }
    return true;                                                // 0x00497bbb
 }
 
 
 //---------------------------------------------------------------------------------------------
 // buildWeaponSlotsFromInventory -- 0x00497bc4.  The header carries the derivation of the two
 // arguments and the hard point row's first dword.  What follows
 // is the instruction-level reading.
 //
 // THE GROW BLOCK IS Vector<T>::increment() EXACTLY, AND THAT IS A MEASUREMENT, NOT A CONVENIENCE.
 // 0x00497bde..0x00497bf0 is `++[eax]; if( [eax] > [eax+4] ) resize( eax, [eax] )`, and inc/tVector.h
 // gives increment() as `if (++element_count > array_size) resize(element_count);`.  The callee
 // 0x00498ca0 -- Ghidra calls it `VectorCtor_i028`, which is wrong on both counts, it is neither a
 // constructor nor generic -- matches Vector<T>::resize line for line, with T's size baked in:
 //
 //     movsx ecx,WORD [ebx+8]  / idiv / test edx,edx / inc edi      blocks = ceil(n / block_size)
 //     lea/shl/sub/shl on ecx -> 312*capacity                       mem_size = blocks*block*sizeof(T)
 //     [ebx+0xc] ? realloc : malloc                                 array ? realloc : malloc
 //     on failure  [ebx]=0, [ebx+4]=0                               element_count = array_size = 0
 //     else [ebx]=n, [ebx+4]=block*blocks, WORD [ebx+0xa]=1         flags = Flags_OwnArray
 //
 // The 312 is sizeof(T), so 0x00498ca0 IS Vector<HardPoint>::resize -- and sizeof(HardPoint)
 // is 0x138.  Binding to the tree's template therefore
 // reproduces the shipped routine rather than standing in for it, the same argument
 // HardPoint::HardPoint uses for TMat3F::identity().
 //
 // -Jg GENERATES A TEMPLATE INSTANCE FOR WHAT THE SOURCE CALLS BY NAME, AND resize IS NOT THAT.
 // The only call to Vector<HardPoint>::resize in this file is the one INSIDE the inline body of
 // increment(), and bcc32 5.2 emitted an EXTDEF for it and no definition -- `Unresolved external
 // Vector<HardPoint>::resize(int)`, from a TU that had just compiled clean.  ssShapeNodes.cpp
 // does not hit this because it names Vector<MountPoint> as a real parameter type, which
 // instantiates the class outright; here the vector is only ever reached through a cast pointer.
 //
 // So the instance is asked for explicitly.  This is a codegen directive, not a model decision --
 // nothing about the transcription changes if a later compiler makes it unnecessary.
```

## 29. `Vehicle::runCallbackOverSetMembers` 0x004adb90 (src/game/code/ssSquadCommand.cpp, 298 bytes, was DIFF)

2026-12-08 17:54, merge 5be98da55.
- Vehicle::runCallbackOverSetMembers: MATCH as a Vehicle member

```diff
@@ -928,66 +928,43 @@ static inline void ssQueueRetreatOrder( Vehicle *owner, Int32 id, const Point3F
 //@WRITTEN 0x004adaf4 ssHandleAttachEventWithChatter
 static bool ssHandleAttachEventWithChatter( Vehicle *self, SSObjectEvent *ev )
 {
    if( (UInt8) ev->partCode != 0 )                           // 0x004adafc
       self->maybePostRandomChatMessage( 0x0c, 2, 1.0f, 2.0f, 0 );  // 0x004adb1a
 
    ssQueueRetreatOrder( self, ev->targetId, (const Point3F *) ev->payload );   // 0x004adb21 .. 0x004adb84
    return true;                                                // 0x004adb89
 }
 
 //---------------------------------------------------------------------------------------------
 // 0x004adb90 runCallbackOverSetMembers, 298 B (code 0x40).  The member walk of 0x004ad910 with
 // no chatter and no marker test.
 //---------------------------------------------------------------------------------------------
-// OPEN: self/n registers swapped (original self esi, n edi, ev in a stack slot); `(void) self;` twice inside the loop gives MATCH (105 of 105), once gives 99, so the original mentions self two more times in the loop, not committed as a stand-in; tried: --probe, (void) self before the loop.
-// OPEN (pass 2, opus): 63/105 (82 layout).  As a Vehicle member (`bool Vehicle::runCallbackOverSetMembers( SSObjectEvent *ev )`,
-// declared beside reorderChildrenAndNotify, `getGroup()` / `getId()` on this, the switch arm `vehicle->runCallbackOverSetMembers( ev
-// )`): no change (63/82), so not kept.  The matched twin 0x004ad910's loop is the same text; there self is mentioned 5 times before it.
-// OPEN (sweep, 2026-12-01): `ssm alloc`: self weighs 3.00, n 5.01, the original has self above n (2.00 short).  `Vehicle *s = self;`
-// first with s in the loop and `if( s->getId() != h->getId() ) { ..; n++; }` gives MATCH: a copy of a parameter, not committed.
-// The loop as a static inline called from here is not expanded (bcc32 does not expand an inline with a loop): 8 bytes.
-// OPEN (pass 3, opus): unchanged, 99/105; the lead is still "self must outrank n: 2.00 short" (self 1 + 2 in the arm after the
-// continues; n 5.01).  Tried the loop's control shapes in one --variants grid: the twin 0x004ad910's `if( self->getId() ==
-// h->getId() ) continue;` (63), `if( h ) { if( type != 0 && self->getId() != h->getId() ) {..} }` (90), the type and id tests
-// joined with `||` into one continue (62), with `&&` into one block (90), nested ifs (99, the same code), `n++` as the call's
-// argument with operands swapped (97).  None adds a mention of self; the parameter copy remains the only match (not committed).
-// OPEN (pass 5, opus): not order (registers only: self/n swapped).  Tried: an unused first parameter `Vehicle *from` on the
-// inline, `ssCaIssueFormation( self, h, .. )` (99, the same code: an inline's unused argument adds no weight).
-// OPEN (pass 4, opus): colouring: n (3.01, index 7) and self (3.00, index 8) both carry the call constraint and demand 2 and conflict, so n goes first and takes ESI; the original needs self ranked above n.  Tried alone: `if( self->getId() == h->getId() ) continue;` (63), `++n;` / `n += 1;` (99, the same code), `if( h != self )` (97).
-// OPEN (pass 6, opus): `alloc --table`: n (c10, loop pass) 3.01, self (c11, list) 3.00: the 0.01 is n's two arm mentions
-// halved inside `if( self->getId() != h->getId() )` (+1/256 each); a tie also goes to n (made first), so self needs a mention
-// more.  `if( c ) continue; rest` is halved like an `if` arm: `else` after each continue gives self 5, n 5.01 (99, the same
-// code).  Tried: `else if` / both `else` / the twin's `== .. continue; else {..}` (63); one `&&` gate (90/98, 300 bytes);
-// nested ifs from `h != 0` (99); the type and id tests in one `||` continue (62).  `--solve` / `--rewrite` fail here ("the
-// debugged compile failed").
-// OPEN (pass 7, opus): by the fold rule n = 1 + 2 x 1.00 (257 units each: after `if( h == 0 ) continue;` and in the id if)
-// = 770 units, self = 1 + 2.00 (513) = 769; n is made first, so self needs +2 units.  Any arrangement of the three tests
-// gives n = 256 + 2 x ( C/2 + 1 ) against self = 256 + C for the id test's weight C: n always ahead, so the original has one
-// more mention of self (or one entry fewer for n) with no code.  `--rewrite c11@4/6/7` MATCH, `c10@9` 100: any extra self
-// mention inside its live range does it (`(void) self;` at the end: right registers, 311 bytes; `h != self &&` in the id
-// test: 105 layout, 302 bytes).  Tried: `n++` as the inline's argument (97/99), `h->getId() != self->getId()` (99, same).
+// A Vehicle member, not a free function over a Vehicle *: `this` is counted once more than a first
+// parameter named `self` (4.00 against 3.00 in the allocator's table), which puts it above the
+// counter (3.01) and in ESI.  The id test is the `if` around the post here, where the twin's is a
+// third `continue`.
 //@WRITTEN 0x004adb90 ssRunCallbackOverSetMembers
-static bool ssRunCallbackOverSetMembers( Vehicle *self, SSObjectEvent *ev )
+bool Vehicle::runCallbackOverSetMembers( SSObjectEvent *ev )
 {
    Int32 n = 1;                                                // ebp = 1
-   for( SimSetIterator itr( (SimSet *) self->getGroup() ); *itr; ++itr )   // 0x0059fd64 / 0x0059fdac / 0x0059fe74
+   for( SimSetIterator itr( (SimSet *) getGroup() ); *itr; ++itr )   // 0x0059fd64 / 0x0059fdac / 0x0059fe74
    {
       Vehicle *h = dynamic_cast<Vehicle *>( *itr );     // 0x004ada08  __DynamicCast
       if( h == 0 )
          continue;
       const BitSet32 hType = h->ssTypeSet();   // the frame copy (0x004ada04..0x004ada0c)
       if( ( hType & SimVehicleObjectType ) == 0 )  // 0x004ada14..0x004ada19
          continue;
-      if( self->getId() != h->getId() )
+      if( getId() != h->getId() )
       {
          ssCaIssueFormation( h, ev->targetId, (Int32) ev->payload, n );   // 0x004ada30..0x004ada84, expanded in place
          n++;                                                     // 0x004ada89
       }
    }
    return true;                                                // 0x004adca3
 }
 
 //---------------------------------------------------------------------------------------------
 // 0x004adcbc reorderChildrenAndNotify, 312 B.  The dead compare-and-select (0x004add28..0x004add4f) is SSSetWalk::operator++.
 //---------------------------------------------------------------------------------------------
 //@WRITTEN 0x004adcbc Vehicle::reorderChildrenAndNotify
```

## 30. `SimGui::HudDlgChat::onKeyDown` 0x0052a8a0 (src/game/code/ssHudDlgChat.cpp, 304 bytes, was DIFF)

2026-12-08 17:54, merge 5be98da55.
- HudDlgChat::onKeyDown: MATCH, the quote loop walks its own pointer

```diff
@@ -110,94 +110,66 @@ void HudDlgChat::setCanvasMeetsMinimumResolution(Int32 resolution)
 //@WRITTEN 0x0052a82c SimGui::HudDlgChat::onWake
 void HudDlgChat::onWake()
 {
    m_tellType = Console->getIntVariable("Tell::Type", IDSTR_TELL_ALL);
    switch (m_tellType) {
    case IDSTR_TELL_PLAYER:
       break;
    case IDSTR_TELL_TARGET:
       m_tellTarget = Console->getIntVariable("Tell::Target", 0);
       break;
    case IDSTR_TELL_TEAM:
       break;
    case IDSTR_TELL_ALL:
       break;
    default:
       break;
    }
    const char *title = SimTagDictionary::getString(manager, m_tellType);
    strncpy(m_text, title, HudChatTextCopyLimit);
    Parent::onWake();
 }
 
-// OPEN (pass 2, Opus): unchanged; `int`/`UInt32`/`DWORD`/`SimObjectId recipient` (alone): no change.
-// OPEN: 101/102 (layout 101). The ssPostChatMessage call loads `manager` (eax) before the zero and recipient registers in the original, after them in ours. ssm try: getManager(), this->manager, a SimManager local, casts on every argument, --probe: none changes the load order.
-// OPEN (pass 3, opus): unchanged, 101/102.  `ssm live --against`: no occupant differs (this EBX, recipient ESI, coordinator
-// EDI in both); what differs is the order the call's register arguments are loaded (the original EAX = manager first, then
-// ECX, EDX; ours ECX, EDX, EAX), which the allocator does not decide.  HudMtrSelectPopUp::onAdd's setTargetTag shows the same
-// thing (the receiver loaded before the argument in the original).  Not tried beyond the earlier passes' forms.
-// OPEN (pass 4, opus): unchanged, 101/102.  `alloc --solve`: MATCH only when `rep` (0.51: two mentions in a switch arm) outranks
-// `this` (8.76), 8.25 short; no other single move of the table matches (97 compiles).  No natural form gives a switch-arm local
-// 17 times its weight: so the argument order follows the table's index order, and the original's table had rep (EAX) ahead of
-// this.  Tried: `recipient = PlayerManager::get(local)->findEntryById(local->getId())->team;` without rep (91), the coordinator
-// test without the local (94), both (89).
-// OPEN (pass 5, opus): bytes-first reading gives our body (the pointer that skips blanks continues into the quote loop: one
-// variable; `line` itself is passed).  Tried: an index `Int32 i` for both loops (`while (line[i] && isspace(line[i])) i++;`,
-// for and while forms, declared at the top or in place): 57/102, the pointer is the original's.
-// OPEN (pass 6, opus): unchanged, 101/102.  The team arm's bytes are ours (local EDI, PlayerManager::get's parameter copy EBP,
-// rep EAX read once for `movzx esi,[eax+0xa4]`): no inline result visible there.  The matched ssGuiChatController calls show the
-// load order follows the recipient's form (a memory read: EAX first; a constant: EDX first, EAX last).  Tried (grid, --combine):
-// `PlayerRep *rep;` and `SimManager *local;` declared at the top, before or after `Int32 recipient;`: all 101, same output.
-// OPEN (pass 7, opus): colouring: every named candidate has the original's register (alloc --against); one load (`mov eax,[ebx+0x44]`) is scheduled two places off: not colouring.
-// OPEN (pass 8, opus): order: 0x0052a999: emission (`-O-S` ours: ECX, EDX, EAX; the window is the three loads after three
-// pushes and ends in the call, so no carried state).  Rule 1: the original's EAX, ECX, EDX is the insertion order only when
-// the first argument (`manager`) has key 0x40 (needs a scratch register: a reference local's member, a CSE temporary, two
-// loads) and recipient and the 0 key 0; ours has manager key 0.  Its code is still one `mov eax,[ebx+0x44]`.  Not found.
-// OPEN (pass 9, opus): not the key.  GuiChatController::sendChatMessage (MATCH, the same static ssPostChatMessage) EMITS
-// (`diff --unscheduled`) `mov eax,[edi+0x44]; xor ecx,ecx; mov edx,0xf` with a constant recipient, M,C,R with a member one and
-// R,M,C with a `UInt8` one; here a constant or a member recipient still gives C,R,M.  All three sibling orders and ours fit
-// "an equal-keyed later argument goes before an EARLIER one only while the earlier one's register is free": EAX is held at
-// the sibling's calls and free at ours, so in the original something is live in EAX across this call's set-up (alloc
-// --solve's rep-before-this is a proxy for it).  Tried: recipient a constant / `m_tellTarget` (C,R,M), `--shapes all --climb`.
+// The quote loop has its own pointer: with p and q both above `this` in the allocator's table (`this` third), the
+// post's `manager` is loaded before its other register arguments, as shipped; one pointer for both loops (`this`
+// second) loads it last, with every register the same.
 //@WRITTEN 0x0052a8a0 SimGui::HudDlgChat::onKeyDown
 void HudDlgChat::onKeyDown(const Event &event)
 {
    char line[HudChatMaxLineBytes];
    char *p;
    Int32 recipient;
    if (m_edit && m_edit->m_lastKeyDown == HudChatEnterKeyCode) {
       m_edit->getText(line);
       p = line;
       while (*p && isspace(*p))
          p++;
       if (*p) {
-         while (*p) {
-            if (*p == '"')
-               *p = '\'';
-            p++;
-         }
+         for (char *q = p; *q; q++)
+            if (*q == '"')
+               *q = '\'';
          switch (m_tellType) {
          case IDSTR_TELL_PLAYER:
          case IDSTR_TELL_TARGET:
             recipient = m_tellTarget;
             break;
          case IDSTR_TELL_TEAM: {
             SimManager *local = SimGame::get()->getManager(SimGame::CLIENT);
             PlayerRep *rep = PlayerManager::get(local)->findEntryById(local->getId());
             recipient = rep->team;
             break;
          }
          case IDSTR_TELL_ALL:
             recipient = SS_CHAT_TO_ALL_TEAMS;
             break;
          }
          ActionCoordinator *coordinator = (ActionCoordinator *) ssPdFindHudObject(manager);
          if (!coordinator->checkChatFloodLimit())
             ssPostChatMessage(manager, recipient, 0, line, 0, 0.0f);
          root->onMessage(0, IDDLG_CANCEL);
          return;
       }
    }
    Parent::onKeyDown(event);
 }
 
 }
```

## 31. `SimGui::HostDelegate::setupWaitRoomCallbacks` 0x00533b1c (src/game/code/ssHostDelegate.cpp, 675 bytes, was DIFF)

2026-12-08 17:54, merge 5be98da55.
- HostDelegate::setupWaitRoomCallbacks: MATCH, the port as activateUDP/IPX's parameter

```diff
@@ -217,109 +217,73 @@ void HostDelegate::saveTeamAllowSettings()
 // Stores the transport the connection combo (0x22ea8) names in the $server::UDPActivate / $server::IPXActivate switches: "IP" the first,
 // "IPX" the second, anything else (the both entry) both.
 //@WRITTEN 0x00533a5c SimGui::HostDelegate::setTransportActivation
 void HostDelegate::setTransportActivation()
 {
    GuiComboBox *combo = static_cast<GuiComboBox *>( m_canvas->getContentControl()->findControlWithTag( IDCBX_CONNECTION_LIST ) );
    GuiTextList *list = combo->getContentTextList();
    const char *transport = list->getSelectedText();
    Console->setBoolVariable( "$server::UDPActivate", false );
    Console->setBoolVariable( "$server::IPXActivate", false );
    if( stricmp( transport, SimTagDictionary::getString( IDSTR_UDP ) ) == 0 )
       Console->setBoolVariable( "$server::UDPActivate", true );
    else if( stricmp( transport, SimTagDictionary::getString( IDSTR_IPX ) ) == 0 )
       Console->setBoolVariable( "$server::IPXActivate", true );
    else
    {
       Console->setBoolVariable( "$server::UDPActivate", true );
       Console->setBoolVariable( "$server::IPXActivate", true );
    }
 }
 
 // Starts the hosted game: the loading screen, a fresh server with its loopback delegate and chat dispatcher, the
 // transports the host screen switched on (a failure leaves $Gui::TransportActivateErrN for the wait room), the
 // mission, and the local client connected over LOOPBACK with the server's password.
-// OPEN (pass 2, Opus): unchanged. With the IPX test `== false` (189 layout, 673 B) tried in a grid: the UDP test `== false` too, `int`/`UInt32 port`, the getIntVariable call inline as the argument: none keeps the IPX port in edi.
-// OPEN: 187 of 191; the IPX sprintf takes edx/ecx where ours takes eax/edx (`mov edx,esi; inc esi`).  The IPX test written `== false`, or through a
-// `bool ok` local, gives the original's sprintf registers but the IPX port is then not copied to edi (189 layout); tried with it: a function-scope
-// port shared by both blocks, `(void) port;`, a separate ipxPort, `Int32 n = errors++;`, a getString local, `!= true`.  --probe: nothing.
-// OPEN (pass 3, opus): unchanged, 187/191.  `ssm live --against` shows no occupant difference (port EDI, sDel EBX, errors
-// ESI in both): the difference is the statement temporary for `errors++` in the IPX sprintf (ours EAX, the original's EDX
-// while the UDP block's is EAX in both), which no occupant list names.  So EAX is taken in the original at that statement.
-// Tried in a grid with the UDP test as is or `== false`: the IPX test as `== false`, `Int32 port; port = ..;` + `== false`,
-// `bool ok = ..; if( !ok )` (each 189 layout: the temporary goes to EDX, the port is not copied to EDI), `!( .. )`, `&& true`
-// (no change).
-// OPEN (pass 4, opus): --flow: the same blocks; its "buf's address 4 times against 2" and phi(0,0,1) lines are the IPX
-// sprintf's errors++ temporary (above), so nothing new.  Re-ran the pass-3 grid plus `sprintf( .., errors ); errors++;`
-// (184) and --probe (no hit): unchanged.
-// OPEN (pass 5, opus): bytes: the UDP and IPX blocks are the same instructions except errors++'s copy (EAX in the first, EDX in
-// the second), with identical code before each `test al,al`; so the IPX block's source differs from the UDP one somewhere that
-// leaves no other trace.  Not retried (passes 3-4 covered the condition forms).
-// OPEN (pass 6, opus): unchanged, 187/191.  The two format strings are separate pool entries with the same text (0x006f6d4a,
-// 0x006f6d97); port goes through EDI in both blocks (a callee-saved register for one use: an inline's parameter?).
-// --shapes --climb --beam 3 (33 variants: decl, inttype, movetouse, namedstring, swapstmt): nothing.
-// OPEN (pass 7, opus): 187/191; yesterday's --scratch reading: after the IPX port's `mov edi,eax` the original's round is
-// one place further.  Tried (grid): `bool ok = sDel->activateTransport( "IPX", port ); if( !ok )` (189 layout, but the port
-// is no longer kept in EDI: `mov ecx,eax`), the same in the UDP block too (178), UDP alone (181), `activated` for `ok`
-// (same outputs), `Int32 port; port = ..;` in either or both blocks (the same output as now).  Left: the form that both
-// names the IPX result and keeps the port in EDI.
-// OPEN (pass 8, opus): colouring: port already has EDI in both blocks as shipped (the call under `!`); what is left is one scratch request more in the IPX block.  Tried in the IPX block alone: `BOOL ok = ..; if( !ok )` / `int` / `Int32` (190 layout but 678 B: a `movsx eax,al`), `bool ok = .. == true;` (191 layout, 683 B: setcc code), `bool ok = .. != 0` (190, 685), `bool failed = !..` (189, 673), `bool ok` with `!ok` or `ok == false` (189, 673: port then ECX), `char`/`Int8`/`BYTE ok` (as now), the port read inside the call (189, 673), `int`/`UInt32 port` (as now).
-// OPEN (1.004, opus): 1.004 0x00535fdc (located by the neighbours' shift; the windows of compare.py found nothing): the same code: no evidence.
-// OPEN (pass 9, opus): scratch, not order (the IPX sprintf's errors++ copy one place along; the instructions keep their order).
-// Rule 1 on `activateTransport( "IPX", port )`: all three arguments key 0, loaded ECX, EDX, EAX in both blocks as shipped,
-// so it adds no request.  Nothing new run.
-// OPEN (pass 10, opus): `--scratch` #64 (the IPX errors++ copy, ours EAX, the original EDX) and #65: the round after the IPX
-// port's `mov edi,eax` (#60, `EDI NEW`, a full restart) gives #61 EDX, #62 ECX, #63 EAX, #64 a new round: EAX.  The original
-// is either #60 made with no request (as `if( ( x = e ) != 0 )` stores; then #63 is EAX NEW and #64 EDX, #65 ECX) or one
-// request more with no code between #60 and #64.  The port must keep 0x1c00 (EDI): `!call` wraps it; `call == 0`, `false ==
-// call`, `!(int) call`, `!(Int32)`, `!(UInt8)`, `!(bool)` give the same as now; `!( call != false )` and `!( call == true )`
-// and the call nested as the argument (`activateTransport( "IPX", Console->getIntVariable( .. ) )`: 189/191, 673 B, only
-// the port in ECX for EDI, and the pool order then "IPX" first) lose the wrap.  Declarations tried: `const Int32 port`,
-// `Int32 port( .. )`, `(Int32)` cast, `UInt16`, `= 0; port = ..` (none both).  --shapes all --within 287-305 --climb: nothing.
+// The port is ESCSDelegate::activateUDP's / activateIPX's by-value parameter, not a local: the parameter is bound to
+// the console read's result with no scratch request (`mov edi,eax` leaves the round where it was), which is what
+// puts the IPX block's `errors++` copy in EDX and its buffer address in ECX; the UDP block compiles the same both ways.
 //@WRITTEN 0x00533b1c SimGui::HostDelegate::setupWaitRoomCallbacks
 void HostDelegate::setupWaitRoomCallbacks()
 {
    char buf[ 256 ];
    Console->evaluate( "guiLoad(\"Loading.gui\");" );
    forceRenderSingleFrame();
    Console->setBoolVariable( "$Gui::ServerCreated", false );
    Console->setVariable( "$Gui::OnErrScreen", "GuiLoadContentCtrl(simCanvas,\"Host.gui\");" );
    Console->setIntVariable( "$Gui::OnExitWaitRoom", 0x186ad );
    Console->evaluate( "newServer();", false );
    Console->evaluate( "focusServer();", false );
    Console->evaluate( "initializeServer();", false );
    SimManager *server = SimGame::get()->getManager( SimGame::SERVER );
    Console->evaluate( "newObject( serverDelegate, ESCSDelegate, true, \"LOOPBACK\", 0);", false );
    Console->evaluate( "newObject( \"\", ChatDispatcher);", false );
    ESCSDelegate *sDel = dynamic_cast<ESCSDelegate *>( server->findObject( "serverDelegate" ) );
    Console->evaluate( "deleteVariables(\"$Gui::TransportActivateErr*\");" );
    Int32 errors = 0;
    if( Console->getBoolVariable( "$server::UDPActivate", false ) )
    {
-      Int32 port = Console->getIntVariable( "$server::UDPPortNumber", 0 );
-      if( !sDel->activateTransport( "IP", port ) )
+      if( !sDel->activateUDP( Console->getIntVariable( "$server::UDPPortNumber", 0 ) ) )
       {
          sprintf( buf, "$Gui::TransportActivateErr%d", errors++ );
          Console->setVariable( buf, SimTagDictionary::getString( IDSTR_ACTIVATE_UDP_FAILED ) );
       }
    }
    if( Console->getBoolVariable( "$server::IPXActivate", false ) )
    {
-      Int32 port = Console->getIntVariable( "$server::IPXPortNumber", 0 );
-      if( !sDel->activateTransport( "IPX", port ) )
+      if( !sDel->activateIPX( Console->getIntVariable( "$server::IPXPortNumber", 0 ) ) )
       {
          sprintf( buf, "$Gui::TransportActivateErr%d", errors++ );
          Console->setVariable( buf, SimTagDictionary::getString( IDSTR_ACTIVATE_IPX_FAILED ) );
       }
    }
    Console->evaluate( "loadMission( $server::Mission );" );
    Console->evaluate( "focusClient();", false );
    Console->setVariable( "$Gui::OnGameExit", "deleteServer();" );
    Console->setBoolVariable( "$Gui::ServerCreated", true );
    Console->setIntVariable( "$client::team", 4 );
    Console->setVariable( "$client::Password", Console->getVariable( "$server::Password" ) );
    Console->setIntVariable( "$Gui::WaitRoomCancelText", IDSTR_KILL_SERVER );
    Console->evaluate( "connect(LOOPBACK);" );
 }
 
 // The mission combo (tag 0x1fc0b): emptied, then one entry per Multiplayer\*.mis (the extension cut off), sorted, the first selected.
 //@WRITTEN 0x00533dc0 SimGui::HostDelegate::populateMissionList
```

## 32. `ssApplyEnabledStateChange` 0x0046abd0 (src/game/code/ssVehicleModule.cpp, 764 bytes, was DIFF)

2026-12-08 17:00, merge 7ea69efe2.
- ssApplyEnabledStateChange: MATCH, a message local per half and the server arm as the if of the else

```diff
@@ -2158,273 +2158,245 @@ void ssPackTargetIdAndMode( Vehicle *vehicle, BitStream *bs )
 // 0x0046ab44, 137 bytes.  THE SECOND READ IS UNCONDITIONAL -- 0x0046abad sits past the gate's own
 // jump target (0x0046ab9e), so it is not inside the flag.  Reading it as gated would eat two bits
 // too few whenever the flag is clear.
 //
 // THIS IS THE READER OF packTargetIdAndMode (0x0046aaf4), which is transcribed below as
 // ssPackTargetIdAndMode -- the two are adjacent in the image and are one codec, not two functions
 // that happen to agree.  The two facts this reader adds to the writer's listing, both from
 // 0x0046ab44's own body:
 //
 //     0x0046ab8c  readInt(10) ; 0x0046ab91 `add eax,0x800` ; 0x0046ab96 -> [esi+0x70c]
 //     0x0046ab9e  else `xor ecx,ecx` ; 0x0046aba0 -> [esi+0x70c] = 0   a clear flag MEANS zero, and
 //                                                                     it is written, not left alone
 //     0x0046abad  readInt(2) ; 0x0046abb6 -> [esi+0x708]
 //     0x0046abc4  applyEnabledStateChange( this, [esi+0x70c], [esi+0x708] )
 //
 // so the field is not a raw ten-bit number: it is a value in { 0 } U [ 0x800, 0xbff ], and 0x800 --
 // the client-id BASE (vehicleCreateRequest.txt) -- is a legal value distinct from 0.  The bias is
 // applied here, not left to the caller.  See ssPackTargetIdAndMode for what the pair means.
 //@WRITTEN 0x0046ab44 ssUnpackFlaggedIntField
 void ssUnpackFlaggedIntField( Vehicle *vehicle, BitStream *bs )
 {
    if( bs->readFlag() )                         // 0x0046ab81
       vehicle->lockClientId = bs->readInt( 10 ) + 0x800;   // 0x0046ab8c, then `add eax,0x800` at 0x0046ab91
    else
       vehicle->lockClientId = 0;                // 0x0046aba0 writes the zero explicitly rather than leaving the field alone
    vehicle->lockMode = bs->readInt( 2 );        // 0x0046abad, unconditional
    ssApplyEnabledStateChange( vehicle, vehicle->lockClientId, vehicle->lockMode );   // 0x0046abc4
 }
 
 //=============================================================================================
 // 0x0046abd0  applyEnabledStateChange  --  759 BYTES
 //=============================================================================================
 //
 // WHAT IT IS.  A vehicle is being told that somebody has targeted it, dropped it, locked a missile
 // on it, or fired one at it.  On the SERVER it records who and what into two replicated fields and
 // -- for two of the four modes -- turns two subsystem-enable records on or off.  On the CLIENT it
 // posts the combat-voice callout for the mode and keeps a one-slot record of who is holding a
 // missile lock.
 //
 // THE GHIDRA NAME DESCRIBES A QUARTER OF THE BODY. `applyEnabledStateChange` is the four
 // setEnabledState calls in the server arm, 0x0046ac5d..0x0046acda -- 125 of 759 bytes. The other
 // 634 are the replication stores and the entire client-side warning machine. A name that fits the
 // whole body is applyTargetLockModeChange.
 //
 // THE ARGUMENTS, from FIVE call sites that share no basis with each other -- see the header's
 // SSSSLockMode block for the list.  EAX is the vehicle being NOTIFIED, not the notifier: at
 // 0x00470883 and 0x0047dc05 it is `[this+0x604]`, the tracked target.
 //
 //     eax   vehicle    the recipient
 //     edx   clientId   the notifier's PlayerManager client id, 2048-based.  0 and 0x800 both mean
 //                      "nobody", and both take the anonymous arm.
 //     ecx   mode       0..3; see SSSSLockMode.  4 and up are reachable only from the wire.
 //
 // *** THE PLAYER LOOKUP IS DEAD AND SO IS THE ON-SCREEN TEXT. ***
 // The named arm resolves the client id all the way to a PlayerManager entry --
 //     manager->vtable[0x68]( 0x273 ) -> __DynamicCast -> findEntryById( pm, clientId )
 // -- and 0x0046ad2f is `xor edi,edi`, which OVERWRITES the result before anything reads it.  Each
 // of the eight mode arms then calls tagToString on one of the eight IDSTR_* strings above and
 // DISCARDS THAT TOO: eax survives from the call to 0x0046adea, where `mov eax,ebx` overwrites it.
 // The only thing either arm passes on is a combat-voice id, with a NULL name pointer
 // (`xor ecx,ecx` at 0x0046ade6 and 0x0046aeb1), so postTeamAdjustedChatMessage substitutes its own
 // default at 0x00476411.
 //
 // That is read, not inferred, and it is why the named and anonymous arms post the SAME three voice
 // ids: the four "%s"-bearing strings and the four anonymous ones differ only in text that is never
 // posted.  Both the lookup and the eight fetches are REPRODUCED -- they are calls with a cost and
 // dropping them would be a different program -- and both are flagged here so a later reader does
 // not "fix" the missing name into the message.
 //
 // The mode/id reading is CONFIRMED by this body; the sentence about the %s is not, because nothing
 // ever fills it in. Recorded in the queue note.
 //=============================================================================================
-// OPEN: the original's frame is 0x104 (a 256-byte local we do not have) and it keeps clientId in esi, mode in ebp (ours the reverse); tried: --probe, (void) text[256] diagnostic (no help, not kept), size()-1 form kept
-// (the original's `dec edx ; jge` has no `test`; `<= 0`, `< 1`, `!( .. >= 0 )`, an Int32 cast, `0L`: none drops it).
-// OPEN (pass 2, opus): class 3 after the frame (137/200, 178 layout).  A bare `char text[ 256 ];` beside `message` gives the
-// original's frame (145, 180 layout, 772 bytes) but is never read, so not kept.  --probe: no variable helps.  Hypothesis for
-// the next pass: the dead getString fetches, the discarded findEntryById and the 256-byte frame are one statement per arm,
-// e.g. an inline with an empty body (or a compiled-out sprintf-like helper) taking `text`, the format and the entry's name:
-// Borland keeps the calls among an inline's arguments, and the extra mentions of clientId would give it ESI over mode.
-// The `dec edx ; jge` may be the head of a `for( i = touchList.size() - 1; i >= 0; i-- )` whose body folded away.
-// OPEN (pass 3, opus): 137/200 (178).  --flow: its "SimGame::get() twice" is kuna naming the dead lookup's __DynamicCast at
-// 0x0046ad20 (noise); its real line is the touch test: the original branches on `dec edx`'s flags, ours adds `test edx,edx`.
-// Tried at both sites (grid): `size() < 1`, `<= 0`, `!size()`, `empty()`, `!( size() - 1 >= 0 )`: none gives `dec; jge`
-// (133-135).  The sweep's e chain (switch/if swaps) +1, not kept.  Also left: mode/clientId swapped between ESI and EBP.
-// OPEN (pass 4, opus): 180/200 (180 layout, 764 bytes = the original's).  Kept: `size() < 1` (bcc32's peephole turns
-// `cmp edx,1` into `dec edx` when EDX dies: the original's `dec; jge` without a test), and the 256-byte frame with the dead
-// fetches as the arguments of an empty inline (below).  Left: only clientId/mode swapped (ESI/EBP).  alloc: vehicle 14.90,
-// mode 5, message 4.83, clientId 4.62, so the original needs clientId > message > mode: two weights moved, not one.
 // The callouts' on-screen text: each arm fetches its "%s"-bearing string and the sender's name into a 256-byte buffer
 // through a formatter that the shipped build compiles to nothing (its arguments are still evaluated: the getString calls
 // and the lookup stay, the name's address does not).  Which formatter it was is not known; this stands for it.
-// OPEN (pass 5, opus): colouring (model right in all 12): vehicle EBX, mode ESI, message EDI are the first three; clientId (demand 3) then EBP.  The original (clientId ESI, mode EBP) is the colouring of the order vehicle, clientId, message first and mode after by demand: clientId above message above mode, as pass 4 said.  Not compiled this pass.
-// OPEN (pass 6, opus): not order: every hunk is clientId/mode swapped between ESI and EBP (the colouring of pass 5); neither
-// rule 1 nor 2 applies.  Nothing new run.
-// OPEN (pass 7, opus): PROVED `alloc --rewrite 'c1@1,c4@2'` (clientId #1, message #2) MATCH 200/200, and `'c1@1,c7@2'`
-// (clientId, then the <temp> of 4, then mode and message by demand) MATCH; `'c1@1'` alone 138.  So: clientId above
-// message and mode, and mode not among the first three.  Weights: clientId 4.62 = `!= 0` 1 + `!= 0x800` 1 + lockClientId 1
-// + findEntryById 1 + 0.11 + 0.20 + 0.11 + 0.20 (the case arms /5); mode 5 = lockMode 1 + `== 3` 1 + three switches 3;
-// message 4.83 = two `= 0` 2 + two posts 2 + 2 x (0.11 + 0.11 + 0.20).  Needs mode below 4.83 AND clientId +0.22: two
-// terms.  Tried: the server switch's arms ending in `return;` (177: the server if folds, but mode 3.51 and clientId 4.12
-// then rank message first), the server gate as `if( mask != 0 ) switch`, the named half ending in `return;` with no else
-// (same); `--shapes` 15 kinds --climb (47 variants): nothing.  `--solve` (one change): nothing.
 inline void ssLockText( char *, const char *, const char * ) {}
 void ssApplyEnabledStateChange( Vehicle *vehicle, Int32 clientId, Int32 mode )
 {
    char text[ 256 ];
-   Int32 message;
    //------------------------------------------------------------------------------------------
    // 0x0046abe0.  THE SERVER ARM.  The manager pair is re-evaluated from scratch here and again
    // at 0x0046af8a in the next function; the shipped code never caches it.
    //------------------------------------------------------------------------------------------
    if( SS_VEH_ON_SERVER( vehicle ) )                                      // 0x0046abf4
    {
       // 0x0046abfa.  STORE ORDER IS MODE FIRST.  The arguments arrive (clientId, mode) and the
       // stores go out (mode -> +0x708, clientId -> +0x70c), which is the reverse.  Kept.
       vehicle->lockMode   = mode;
       vehicle->lockClientId = clientId;
 
       vehicle->setMaskBits( 0x40000 );        // 0x0046ac0d
... (159 more lines: git diff -W 0477f070d 7ea69efe2 -- src/game/code/ssVehicleModule.cpp)
```

## 33. `Vehicle::pullOffPart` 0x00473984 (src/game/code/ssVehicleModule.cpp, 756 bytes, was DIFF)

2026-12-08 17:00, merge 7ea69efe2.
- Vehicle::pullOffPart: MATCH, one node local, world before debris, obj = debris[ i ] = new

```diff
@@ -7544,239 +7516,182 @@ void ssPullOffPartByType( Vehicle *vehicle, Int32 code )
 //---------------------------------------------------------------------------------------------
 // 0x00473958, 42 B (44 span, 2 nop).  Ghidra: detachPartByType.  The WRITE-1 half of the node
 // pair (header, "A GHIDRA NAME PAIR"):
 //
 //     0x00473958  if( ![[v+0x204]+0x180] ) return ; if( [v+0x210] ) return
 //     0x00473972  node = lookupObjectByTypeIndex( v, code (edx, untouched), -1 )   ; 0x00469e90
 //     0x0047397c  putOn( node, 0 )                                                  ; 0x00631fc0
 //
 // NO NULL TEST ON THE LOOKUP'S RESULT -- 0x0047397a goes straight to the call.  Reproduced.
 //
 // 2026-10-06 (PS22): BYTE-EXACT.  `code` is an Int32, not a UInt8: the shipped body hands EDX to
 // the lookup untouched, which only a full-width parameter compiles to (a UInt8 is widened first,
 // and spilled), and the lookup's own parameter is Int32.  The result is a named local before the
 // call -- that, and the view's member reads, is what keeps ECX the scratch register as shipped.
 //@WRITTEN 0x00473958 ssDetachPartByType
 void ssDetachPartByType( Vehicle *vehicle, Int32 code )
 {
    if( ( vehicle->vehicleDefinition )->regionNodeIndices == 0 || vehicle->destructionState != 0 )   // 0x00473958..0x00473970
       return;
    TS::ShapeInstance::NodeInstance *node = vehicle->findRegionNode(code, -1 );
    TS::PartInstance::putOn( node, false );                          // 0x0047397c
 }
 
 //=============================================================================================
 // 0x00473984  pullOff  --  746 BYTES, 698 REPRODUCED CONSERVATIVELY (746 GENEROUSLY); SEE BELOW
 //=============================================================================================
 //
 // THE REAL ONE.  0x00473478 (89 B, in ssAreaDetach.cpp) and 0x004734e0 (127 B, nowhere) are its
 // two forwarders; 0x0047392c, 0x00631e20 and 0x00631f44 share its Ghidra name and are three other
 // functions.  See the header.
 //
 // FIVE ARGUMENTS, `ret 0x8`.  The forwarder settles every one of them:
 //     eax        vehicle
 //     edx        code    -- 0x004734bd `movzx edx,BYTE PTR [ev+0x20]`, so a UInt8
 //     ecx        pos     -- 0x004734c1 `lea ecx,[esp+0x14]`, the Point3F the forwarder just built
 //                           as vehicle[0x4a0] + ev[0x24].  Read as three floats at 0x00473b8a.
 //     [ebp+0x0c] dir     -- 0x004734ba `push ecx` with ecx = &ev[0x30].  Handed to applyImpulse.
 //     [ebp+0x08] flag    -- 0x004734bb `push 0x1`.  Only `bl` is ever tested.
 //
 // TWO ARMS, AND THE FLAG CHOOSES BETWEEN THEM:
 //     flag != 0   0x00473a0f  build real debris: one SimPartDebris per pulled part, each given
 //                             the part's world transform, the vehicle's velocity and an impulse
 //                             away from `pos`, then a cloud object handed to the manager.
 //     flag == 0   0x00473c2a  just pull every part off the shape.  No allocation at all.
 // Both then fall into the common tail at 0x00473c4d.
 //
 // *** THE GUARDS RETURN BEFORE THE VECTOR IS CONSTRUCTED. ***  0x004739aa and 0x004739bb both jump
 // to 0x00473c65, which is PAST the destructor call at 0x00473c60.  That is correct, not a leak:
 // the Vector's constructor at 0x004739c8 has not run either.  A transcription that puts the
 // guards after the declaration would run a destructor on an object that was never built.
 //
 // *** THE IDENTITY MATRIX IS WRITTEN IN A NON-MONOTONE ORDER AND THAT ORDER IS KEPT. ***
 //     0x00473aca  fld 0.0f  (ds:0x00473c70)
 //     fst +0x20 ; fst +0x18 ; fst +0x1c ; fst +0x10 ; fst +0x0c ; fstp +0x08
 //     0x00473ae2  fld 1.0f  (ds:0x00473c74)
 //     fst +0x24 ; fst +0x14 ; fstp +0x04
 // +0x18 comes BEFORE +0x1c, so it is not a descending run; it is one `fst` chain per constant with
 // the compiler free to pick an order.  Written literally.  This project has twice paid for
 // "tidying" a store order -- once on a descending run that was real, once on a right-to-left
 // assignment chain in the source -- so the rule here is transcribe, do not sort.
 //
 // *** THE ONE COVERAGE FIGURE THAT DEPENDS ON A JUDGEMENT, AND BOTH NUMBERS ARE STATED. ***
 // The block at 0x00473b3b..0x00473b76 is SIXTY bytes and marshals the 52-byte transform onto the
 // stack by hand: `add esp,-0x34`, store the flags word, `rep movsd` 9 dwords, then three position
 // dwords, then the call.  That is Borland's struct-by-value call sequence, and this file emits a
 // by-value C++ argument, which the SAME compiler with the SAME flags lowers the same way.
 //
 //   Counting the marshalling as reproduced (it is what the argument compiles to):  746 / 746.
 //   Counting only the instructions this file names -- the `mov [edx+esi*4],eax` store (3 B), the
 //   `mov eax,ebx` and `mov dl,1` argument loads (4 B) and the call (5 B) -- leaves 48 bytes of
 //   marshalling unclaimed:                                                        698 / 746, 93.6%.
 //
 // The SECOND number is the one carried into the queue note's total, because it is the one that
 // cannot flatter the transcription.  Nothing else in these 746 bytes is unreproduced.
 //
 // TWO ALLOCATIONS ARE NEVER FREED HERE and that is the shipped ownership model, not a bug found:
 // the `new void*[n]` array at 0x00473a93 and every SimPartDebris in it are handed to
 // constructPartDebrisCloud at 0x00473c12, which the manager then owns.  If n == 0 the array is
 // never allocated AND the cloud is never built (0x00473bf5), so the null array is never passed.
 //
 // A GLOBAL IS CLEARED BEFORE EVERY `operator new`.  0x00473b0a writes 0 to ds:0x006d9298 inside
 // the loop, once per part.  Nothing in this tree names that dword.  Reproduced where it is.
 //
-// OPEN (pass 2, opus): 212/248 (230 layout; was 117/179): the sweep's chain, `parts[ i ]` and `debris[ i ]` written at each use
-// (no part/obj locals), puts `this` in its [ebp-4] slot as the original has it.  Left: the original still holds parts[ i ] in
-// EBX with &->fRootDeltaTransform in EDI for the m_mul/identity pair, and the new debris in EBX (stored once, `mov [edx+esi*4]`);
-// ours re-reads parts[ i ] and walks a debris pointer in EBX.  --flow: the same blocks now; it counts parts[ i ] read 3 times
-// against 1.  Tried on this body (grid): a `part` local (185/223), `obj = new ..; debris[ i ] = obj;` or `obj = debris[ i ] =
-// new ..` with obj at the later uses (110-149: `this` leaves its slot); --shapes --climb --beam 3: nothing.
-// OPEN: 179/248 layout-blind (was 166).  Fixed: `bool flag` (only bl is tested), the resource manager and the debris array
-// uninitialised on the paths that skip them (no zero store in the original), the impulse a Point3F temporary in the argument
-// list (three scalar slots copied into it), the debris read back from the array.  Left: the original stores all three register
-// parameters (this, code, pos) to frame slots on entry and reads the vehicle from its slot at every use, keeping flag/d (ebx),
-// the resource manager (edi), n (esi), and in the parts loop i (esi), part then obj (ebx), &part->fRootDeltaTransform (edi) in
-// registers; ours keeps `this` in ebx and part in memory.  Tried: free function over Vehicle *, member (current), a static inline
-// body (never expanded: it has loops), --probe (nothing), `obj = debris[ i ] = new ..`.
-// OPEN (pass 3, opus): 212/248 (230), unchanged.  The bytes: all three register parameters homed and read from their slots
-// (none is a register candidate: likely pushed out of the 31 by the loop temporaries), part = parts[ i ] read once into EBX,
-// `lea edi,[ebx+0xa0]` held across m_mul for the identity (a `TMat3F &` or the address CSE'd), the new debris in EBX after
-// part, stored once.  Tried (whole loop body): `TS::PartInstance *part = parts[ i ]; TMat3F &delta = part->fRootDeltaTransform;
-// .. SimPartDebris *obj = new ..; debris[ i ] = obj; obj->..` 99/167, the same without delta 116/175, part + delta with
-// debris[ i ] at each use 154/201, delta alone (parts[ i ] at the new) 187/206: every named local brings `this` back into
-// ESI.  Next: `ssm alloc` on the part+obj body to see how far `this` is from the 31st place.
-// OPEN (pass 4, opus): 212/248 (230 layout), 768 against 756 bytes.  `alloc --scratch` #36: the original keeps
-// findRegionNode's result in EAX and builds shapeInstance in EDX (`xchg edx,eax`), ours copies it to EDX first: a named
-// `TS::ShapeInstance::NodeInstance *node = findRegionNode( code, 0 );` gives that (216/233) but 772 bytes, and moves the
-// verdict to #38 (`if( parts.size() )`: the original's size is a candidate); `Int32 count = parts.size(); if( count ) ..[ count ]`
-// on top 194/232, `!parts.empty()` the same as without.  With the node local, the loop-body locals of pass 3 (part, obj, both)
-// are still 116..147.  Not kept: bytes move away; the loop's re-read of parts[ i ] (the 31-entry cut) is the bigger difference.
-// OPEN (pass 5, opus): size 768 against 756.  `alloc`: 36 entries (no cut); `this` (18.83) is homed because @temp1 (the
-// parts[ i ] subexpression, 9.58 doubled) and the loop counters take the callee-saved registers.  A `TS::PartInstance *part`
-// with `SimPartDebris *obj` gives this EBX and 736 B (116/175); part alone 768/772 B, part + `TMat3F &delta` 768 B
-// (183/202): none reproduces the original's part EBX / delta EDI / this-in-slot.
-// OPEN (pass 6, opus): colouring: not reached beyond `alloc --against` (36 entries, the 31-entry cut; i, debris, tag differ).
-// OPEN (1.004, opus): 1.004 0x00475558 is this body instruction for instruction (registers and slots the same): no evidence.
-// OPEN (pass 7, opus): 212/248 (230), 768 against 756.  --flow: the original reads parts[ i ] once and forms
-// `&part->fRootDeltaTransform` once; its debris calls take the new object's value, not debris[ i ].  Tried again (whole
-// loop body): `part` + `SimPartDebris *obj` (debris[ i ] = obj) 116/175 at 736 B, the same with part, obj, world and i
-// declared C-style above the loop (the same code), `part` alone with debris[ i ] at each use 168/215 (776 B).
... (125 more lines: git diff -W 0477f070d 7ea69efe2 -- src/game/code/ssVehicleModule.cpp)
```

## 34. `ESNavMarker::onSimRenderQueryImage` 0x0048d670 (src/game/code/esNavMarker.cpp, 1012 bytes, was DIFF)

2026-12-08 17:00, merge 7ea69efe2.
- ESNavMarker::onSimRenderQueryImage: MATCH, EulerF( .. ).makeMatrix( &spin ) on a named matrix

```diff
@@ -213,132 +213,96 @@ namespace
 //---------------------------------------------------------------------------------------------
 // onSimRenderQueryImage -- 0x0048d670, 1012 B, slot 48 (Ghidra: alignMarkerToGroundAndAnimate).  Builds the marker's render image
 // every frame and does the marker's animation step.
 //
 //   * Mission editor open: the marker is shown finished -- its thread is set to forward at full rate and moved to the end of the
 //     sequence, and the animation clock is stamped.
 //   * Otherwise the marker draws only when it is displayable AND its thread has left the start of the sequence (position squared
 //     under 1e-4 means "not yet animated in", so nothing is drawn), and only while the HUD manager (object 0x28b) exists and is
 //     watching a vehicle (its +0x270).  A client without a HUD, or with no vehicle, draws no markers.
 //   * A stale ground alignment (set by every transform event) is rebuilt: a line is traced from 1 below to 10 above the marker's
 //     position against the world container (mask 6), the surface normal found becomes the marker's up axis (straight up when
 //     nothing is hit), and right = (0,1,0) x up normalised, forward = up x right fill the rows of groundAlignment.
 //   * The marker's rotation is that alignment spun about z by the world time (one radian per time unit), then the thread is
 //     advanced by the time since the last step and the node transforms are brought up to date.
 //   * The image sorts by its camera depth like every translucent object: near/depth, or 0.99 when it is nearer than the near plane.
 //   * Last, SimMarker's handler fills the query with the image.
 //
 // WHAT THE SHIPPED CODE LEAVES UNSET: the trace's SimContainerQuery id, type and detail are never written, so
 // id (the object excluded from the trace) is stack garbage. The thread's position at the start of the
 // sequence, squared against 1e-4: the marker has not begun to animate in.
 static inline bool navMarkerAtRest( RealF position )
 {
    RealF distance = position - 0.0f;                                 // 0x0048d6d6  ds:0x0048da50
    return distance * distance < 0.0001f;                             // 0x0048d6e0..0x0048d6f1
 }
 
-// OPEN: 253/258. The inlined animation time step: the original loads manager into eax (`mov eax,[ebx+0x44]; fld [eax+0x80]`), ours edx, and the thread chain eax/ecx/edx rotates the same way. ssm try --probe nothing; `float elapsed` local (+1 layout, -62 exact), operand order, `this->` spelled: no change.
-// Review also tried: a Thread * local (-4), getManager(), a negated reversed difference, RealF( ... ), `placement` replaced by transform (worse:
-// the original keeps &transform in esi across the calls, so a reference local or an inline parameter is real), --permute 296-298.
-// Round 77: a cast on groundAlignment or &placement in the m_mul, -( last - now ): no change.
-// OPEN (pass 3, opus): unchanged, 253/258.  `float now = manager->getCurrentTime(); ..AdvanceTime( now - lastAnimationTime )`
-// gives the thread chain the original's registers (256 layout) but stores now (1020 B; the manager still EDX); a Thread *
-// local (249), `(float)( .. )` on the argument and `spin.set( spinAngles )`: no change.
-// OPEN (pass 4, opus): 253/258.  --scratch decodes only 7 of the buffer's instructions here (every later request sits at a
-// negative offset), so its "agrees with the round" verdict says nothing.  By hand: the original loads manager (EAX), then the
-// thread chain EDX, ECX, `this` EAX: the argument is evaluated before `inst->getThread( 0 )`; ours requests the chain's first
-// load first.  Tried: `-( lastAnimationTime - now )` (same), `(RealF)( .. )` (same), the client manager through SimGame (does
-// not compile here); `inst->fThreadList[ 0 ]` is private.
-// OPEN (pass 5, opus): 253/258.  `alloc --scratch` now decodes it: #78, manager's load EDX from the round {EDX} after
-// m_mul, the original EAX ("a candidate").  darkstar's simExplosion.cpp writes the step `float dTime = (float)
-// manager->getCurrentTime() - prevAnimTime; .. thread->AdvanceTime( dTime );`: here that gives the thread chain the
-// original's registers (254 layout) but homes dTime (frame +4, 191 exact) and manager stays EDX.  Also tried: `(float)` /
-// `RealF( .. )` on the time alone (same as now), a `Thread *thread` local (249); --probe-accessor: none of 1 raises.
-// OPEN (pass 6, opus): 253/258, unchanged.  Read by the round rule from `--scratch` (#75 EDX, #76 EAX NEW, #77 ECX for m_mul's
-// fastcall arguments, then #78 manager EDX from {EDX}): the original's EAX, EDX, ECX, EAX for #78..#81 is exactly what one
-// more request with no code of its own between m_mul's call and the manager load gives (the round emptied, #78 restarts at
-// EAX); a candidate for manager would not give the chain's EDX, ECX.  dTime (a float) is always homed, so it is not the
-// original's form.  The shapes climb (beam 3: 7 variants, chainsplit/resultlocal/structcopy) finds nothing.  Next: what
-// request m_mul's result or the step's operands make in the original (a used return value, a conversion) with no code.
-// OPEN (colouring pass, opus, 2026-12-02): not a colouring difference: the hunks are a scratch register or one instruction scheduled a place off (layout diff read only; alloc not run).
-// OPEN (pass 7, opus): scratch, not order.  Rule 1 (0x41c450) read on AdvanceTime( this, float ): the walk gives `this` (the
-// chain, key 0x40) its register EAX first and pushes the float argument at once, so the float's manager load cannot take EAX:
-// ours EDX.  The original's manager EAX says its float was computed before `this` held EAX (not as this call's stack argument
-// during the walk); the forms that do that (pass 3's `now`, pass 5's dTime) home a float.  Nothing new run.
-// OPEN (pass 8, opus): 252/258 (257 layout, was 253/253).  The manager's EAX was the m_mul call's argument requests, not this
-// statement: `m_mul( RMat3F( spinAngles ), .. )` (the RMat3F(EulerF) inline's temporary as the first argument) requests &spin's
-// EAX before &groundAlignment's EDX, and the round restarts at EAX for the manager; the thread chain gets EDX, ECX, EAX.  Left:
-// the frame (the original homes the 40-byte matrix at +0x108 BEFORE the EulerF at +0x130: ours the EulerF first) and the
-// original emits `lea edx,[ebx+0x1fc]` before `lea eax,[spin]`.  Tried: `m_mul( RMat3F( EulerF( .. ) ), .. )` (the same
-// output), `spin.set( spinAngles )` / `spin.set( EulerF( .. ) )` then m_mul (as before), `m_mul( spin.set( EulerF( .. ) ), .. )`
-// (manager EAX, but the set's returned reference replaces the `lea eax`: 243/255, 1004 B), a member inline
-// `advanceThread( float )` (the float homed and pushed, 254 layout); with an unused `RMat3F spin;` declared first (a
-// locator, not kept) the frame is right but the lea order stays EAX first.
 //@WRITTEN 0x0048d670 ESNavMarker::onSimRenderQueryImage
 bool ESNavMarker::onSimRenderQueryImage( SimRenderQueryImage *query )
 {
    if( esNavMarkerEditorOpen )                                       // 0x0048d67d
    {
       inst->getThread( 0 )->setTimeScale( 1.0f );                    // 0x0048d686..0x0048d693  thread +0x18
       inst->getThread( 0 )->AdvancePosition( 1.0f, true );           // 0x0048d69f  0x0062dc04
       lastAnimationTime = manager->getCurrentTime();                 // 0x0048d6a4..0x0048d6ad
    }
    else
    {
       if( !displayable || navMarkerAtRest( inst->getThread( 0 )->getPosition() ) )   // 0x0048d6b8..0x0048d6f9  thread +0x1c
          return false;                                               // 0x0048d6fb
       SimGui::HudManager *hud = dynamic_cast<SimGui::HudManager *>( manager->findObject( (SimObjectId) 0x28b ) );   // 0x0048d702..0x0048d72e
       if( !hud || !hud->m_watchedVehicle )                           // 0x0048d731..0x0048d73d  +0x270
          return false;                                               // 0x0048d73f
    }
 
    if( groundAlignmentStale )                                        // 0x0048d746
    {
       SimContainerQuery cq;                                          // id, type, detail left unset as shipped
       cq.box.fMin = cq.box.fMax = transform.p;                       // 0x0048d754..0x0048d786
       cq.box.fMin.z -= 1.0f;                                         // 0x0048d78a  ds:0x0048da58
       cq.box.fMax.z += 10.0f;                                        // 0x0048d798  ds:0x0048da5c
       cq.mask = 6;                                                   // 0x0048d7af
       SimContainer *root = 0;
       root = findObject( manager, SimRootContainerId, root );        // 0x0048d7ba  0x00407c04
       SimCollisionInfo info;                                         // 0x0048d7c5
       Point3F right;
       Point3F forward;
       Point3F up;
       Point3F ahead;
       if( root->findLOS( cq, &info, SimCollisionImageQuery::High ) ) // 0x0048d7d8  slot +0x90, detail 3
          m_mul( info.surfaces[ 0 ].normal, (const RMat3F &) info.surfaces.tWorld, &up );   // 0x0048d7f7  0x0065ed38, the RMat3F overload
       else
          up.set( 0.0f, 0.0f, 1.0f );                                 // 0x0048d801..0x0048d818
       ahead.set( 0.0f, 1.0f, 0.0f );                                 // 0x0048d81e..0x0048d83b
       m_cross( ahead, up, &right );                                  // 0x0048d853  0x0065ea5f
       right.normalize();                                             // 0x0048d863..0x0048d8b1
       m_cross( up, right, &forward );                                // 0x0048d8c9
       groundAlignment.setRow( 0, right );                            // 0x0048d8d1..0x0048d8f4
       groundAlignment.setRow( 1, forward );
       groundAlignment.setRow( 2, up );
       groundAlignmentStale = 0;                                      // 0x0048d93d
    }
 
    TMat3F &placement = transform;
-   EulerF  spinAngles( 0.0f, 0.0f, manager->getCurrentTime() * 1.0f );   // 0x0048d949..0x0048d97f
-   m_mul( RMat3F( spinAngles ), groundAlignment, &placement );       // 0x0048d98d  0x0065ebf0, 0x0048d9a1  0x0065f324
+   RMat3F spin;                                                      // +0x108, above the angles' temporary at +0x130
+   EulerF( 0.0f, 0.0f, manager->getCurrentTime() * 1.0f ).makeMatrix( &spin );   // 0x0048d949..0x0048d98d  0x0065ebf0
+   m_mul( spin, groundAlignment, &placement );                       // 0x0048d9a1  0x0065f324
 
    inst->getThread( 0 )->AdvanceTime( manager->getCurrentTime() - lastAnimationTime );   // 0x0048d9a6..0x0048d9c6
    lastAnimationTime = manager->getCurrentTime();                    // 0x0048d9cb..0x0048d9d4
    inst->animate();                                                  // 0x0048d9e0  0x0062ef38
... (16 more lines: git diff -W 0477f070d 7ea69efe2 -- src/game/code/esNavMarker.cpp)
```

## 35. `SimGui::HudBaseCtrl::onAdd` 0x0050e690 (src/engine/SimGui/code/ssHudBaseCtrl.cpp, 268 bytes, was DIFF)

2026-12-08 17:00, merge 7ea69efe2.
- HudBaseCtrl::onAdd: MATCH through HudLayout::getFraction( group ) by value

```diff
@@ -94,73 +94,35 @@ void HudBaseCtrl::setPositionFraction( Point2F fraction )
 //---------------------------------------------------------------------------------------------
 // 0x0050e660, 48 B, slot +0x100.  The point (two ints on the stack, `ret 8`) lies inside [0, extent].
 //@WRITTEN 0x0050e660 SimGui::HudBaseCtrl::containsPoint
 bool HudBaseCtrl::containsPoint( Point2I pt )
 {
    if( pt.x < 0 || pt.x > extent.x || pt.y < 0 || pt.y > extent.y )     // 0x0050e666..0x0050e684
       return false;                                                     // 0x0050e686
    return true;                                                         // 0x0050e68a
 }
 
 //@WRITTEN 0x0050e690 SimGui::HudBaseCtrl::onAdd
-// OPEN: 83/90, same size. Only the second `if( layout && m_layoutElementId != 0 )` block differs: original allocates the by-value Point2F temp (add esp,-8) before reloading the id and puts the fraction's y through eax; ours loads the id first and uses ecx. Tried: group declared once at the top, inline group expression, Point2F local, `m_layoutElementId` bare test.
-// OPEN (pass 2, opus): the same 83/90.  The probe's only hit is `(void) m_layoutElementId;` at the end (85); `Int32 id = m_layoutElementId;`
-// in the second block also gives 85 but leaves the id loaded before the `add esp`.  Tried, each alone in the second block: the whole
-// expression inline, a `Point2F fraction` local, an `ElementState &` reference, the arms inverted (`!layout || id == 0`), an early
-// `return true;` in the layout arm, `layout != NULL`, the operands of && swapped, one `Int32 group` for both blocks: none better.
-// OPEN (pass 3, opus): 83/90.  `live --against`: every named occupant agrees (this EBX, layout ESI, group EDI); only the second
-// block's temporaries differ (the id tested in EDX, not EAX; y through EAX, not ECX).  Tried in the second block alone: `if( layout
-// && m_layoutElementId )`, `layout != NULL`, `( m_layoutElementId != 0 )`, `!( !layout || .. == 0 )`, a Point2F local, an explicit
-// `Point2F( .. )` argument (all 83), the whole block as one ternary argument (75), `if( !layout || id == 0 ) .. else ..` (83, 264 B),
-// nested `if( layout ) if( id ) { ..; return true; }` (74).
-// OPEN (pass 4, opus): 83/90.  Read from the bytes first: block 1 is ours exactly (group computed before `add esp,-8`); in block 2
-// the original allocates the argument space first and computes the group (still in EDI) after it, i.e. inside the call's
-// argument, and copies the Point2F with no interleaved `mov eax,ebx`.  Tried in block 2: the whole expression as the argument
-// (`setPositionFraction( layout->elements[ HudManager::ElementTable[ m_layoutElementId ].group ].fraction )`: the id test then
-// takes EDX as the original's, but the group is a scratch temp, 78/82), a `Point2F fraction` set in both arms and passed once (60).
-// OPEN (pass 6, opus): colouring: every named candidate has the original's register (alloc --against); scratch order only.
-// OPEN (pass 5, opus): 83/90; --scratch: request #26 (block 2's `mov edx,eax` copy of the id: ours EDX, the original ECX):
-// "the original made one request more since the restart at the id load", and #30 (the fraction's y: ours ECX, the original
-// EAX): "a candidate".  The original loads the id into EDX where ours takes a new round's EAX: EAX is not free or not
-// allowed there in the original.  Tried in block 2 alone: `const Point2F &fraction = ..; setPositionFraction( fraction );`
-// (79), `ElementState &element = layout->elements[ group ];` / a pointer (79 layout), `Point2F fraction; fraction = ..;`
-// (78); shapes readlocal,chainsplit,asgncond --climb: nothing.
-// OPEN (pass 7, opus): order: block 2's `add esp,-8` before the id reload: emission (`-O-S` ours: the whole group computed,
-// then `add esp`; the original emits `add esp` first), and the id in EDX says EAX was unavailable there (as for a call's
-// argument with `this` reserved).  But ours emits the same code with group computed inside the argument (`elements[ group =
-// .. ]`, 83: a stand-in, only a probe) and through a file-local inline `ssHudElementGroup( id )` (78/82): bcc32 computes
-// the argument's source address before the stack space either way.  What the original evaluates after `add esp` is open.
-// OPEN (pass 8, opus): `add esp,-8` is the by-value Point2F's space, not a cleanup; the scheduler places it freely against
-// the id load, so the order follows the registers: block 2's reload of the id is EDX in the original where a new round
-// gives ours EAX (#25), so EAX is held or excluded from the test (#24) to `mov eax,edi` (#28), and y (#30) is EAX again.
-// Tried: a HudLayout member accessor `getFraction( group )` / `getElement( group ).fraction` in the argument (78, the same
-// as the whole expression in place: the address is still formed before `add esp`), `--shapes all --climb --within` block 2.
 bool HudBaseCtrl::onAdd()
 {
    if( !Parent::onAdd() )
       return false;
 
    Hud::HudLayout *layout = static_cast<Hud::HudLayout *>( manager->findObject( HudLayoutObjectId ) );
    if( layout && m_layoutElementId != 0 )
-   {
-      Int32 group = HudManager::ElementTable[ m_layoutElementId ].group;
-      setPositionFraction( layout->elements[ group ].fraction );
-   }
+      setPositionFraction( layout->getFraction( HudManager::ElementTable[ m_layoutElementId ].group ) );
    else
       setPositionFraction( m_positionFraction );
 
    setCanvasMeetsMinimumResolution( ssHudCanvasMeetsMinResolution( manager ) );
 
    if( layout && m_layoutElementId != 0 )
-   {
-      Int32 group = HudManager::ElementTable[ m_layoutElementId ].group;
-      setPositionFraction( layout->elements[ group ].fraction );
-   }
+      setPositionFraction( layout->getFraction( HudManager::ElementTable[ m_layoutElementId ].group ) );
    else
       setPositionFraction( m_positionFraction );
    return true;
 }
 
 //---------------------------------------------------------------------------------------------
 // 0x0050e79c, 36 B, slot 14.  Control::onRemove (0x005c8198), then let go of the mouse if this
 // control holds it.
 //@WRITTEN 0x0050e79c SimGui::HudBaseCtrl::onRemove
```

## 36. `SimGui::HudMtrCommand::setCanvasMeetsMinimumResolution` 0x005293ac (src/game/code/ssHudMtrCommand.cpp, 648 bytes, was DIFF)

2026-12-08 17:00, merge 7ea69efe2.
- HudMtrCommand::setCanvasMeetsMinimumResolution: MATCH through SSCampaignRoster::getPilot

```diff
@@ -109,159 +109,130 @@ bool HudMtrCommand::onAdd()
 //@WRITTEN 0x00529390 SimGui::HudMtrCommand::onRemove
 void HudMtrCommand::onRemove()
 {
    gSSOrderMenuActive = 0;
    popCommandActionMap();
    Parent::onRemove();
 }
 
-// OPEN (pass 2, opus): the pilot ternary result goes through ecx in the original and edx in ours, and the second `if (!gSSOrderMenuGeneral)` loads al where ours uses dl (181 of 188); tried (each alone and in grids): pilot declared apart, `pilot != NULL && pilot->name != NULL`, `slot >= 1 && slot <= 3 ? pilots[slot] : 0`, `!(bool)gen`, `gen == false`, `for (Int32 j...)` and i++ in the count loop, --probe (no hit).
-// OPEN (pass 3, opus): bytes-first reading gives this body (pilot in a stack slot, the commandSquadSlots pointer at [esp+4], the
-// squad flags walked in EBP); both hunks are a scratch register one place behind (ternary result EDX for ECX, the flag's DL for AL).
-// Tried: the ternary on commandSquadSlots[i] with no slot local (174), `slot >= 1 && slot <= 3 ? pilots[slot] : 0` (180), the last
-// block as `if (gSSOrderMenuGeneral) return;` (no change); --shapes --climb --beam 3: 185 layout only through `Int32 limit = 3;
-// .. slot < 1 || slot > limit` with limit expanded at one use (a contortion, not kept).
-// OPEN (pass 4, opus): unchanged, 177/181.  `live --against`: every named candidate has the original's register; only the two
-// temporaries differ.  Tried: a roster inline `CampaignState *getPilot( Int32 slot ) { return slot < 1 || slot > 3 ? 0 :
-// pilots[ slot ]; }` (the same ternary sits at three more sites) for the pilot: same output; `displayed` reused for the count
-// (same output); `selected++` (same); the extent.y sum with padding.y last (170); `displayed = orders.size() > 10 ? 10 :
-// orders.size()` (157); `displayed >= 10` (176).
-// OPEN (pass 5, opus): 177/188 (181).  Yesterday's --scratch reading: the pilot ternary ECX (ours EDX), the second flag test AL
-// (ours DL); this round's log did not finish (over an hour under load).  Tried (grid): `Int32 slot; slot = ..;`, `const Int32
-// slot`, `CampaignState *pilot; pilot = ..;` (all the same output), `pilot = 0; if( slot >= 1 && slot <= 3 ) pilot = ..;` (175).
-// OPEN (pass 6, opus): colouring: every named candidate agrees with the original (alloc --against); the two differences are scratch temporaries (the ternary result, the flag byte): not the colouring of a candidate.
-// OPEN (1.004, opus): 1.004 0x0052b84c adds a second getStrWidth (a constant string) to the first loop's width, held in EDI across the call: EDI is then the width's in loop 1 and the flag walker's in loop 2, orders loses EDI and is homed at [esp], and pilot takes EBP (the ternary computed straight into it).  So pilot is a named candidate that the target homes only because this, i, orders and the walker hold the four callee-saved registers; the commandSquadSlots walker is homed at [esp+4] in both.  No evidence on the ternary's ECX or the flag's AL.
-// OPEN (pass 7, opus): scratch, not order (no instruction moves; neither rule 1 nor 2 applies: no call or block edge at
-// either hunk).  Read: after `mov al,[ebp]`, `mov edx,[esp+4]`, `mov eax,[edx]` (slot), identical in both, the original's
-// ternary takes ECX: one request more with no code between slot's load and the `xor`.  Nothing new run.
-// OPEN (pass 8, opus): 183/188 (183), 648 B = the original's.  `displayed++;` after the clamp and `* displayed` in the height
-// sum (or `* ++displayed`) give the second flag test's AL: `( displayed + 1 )` asked {EAX} for its `inc eax` (#61), which
-// left the round {EDX}.  Left: the ternary ECX (ours EDX).  `--scratch`: #24 flag AL, #25 the walker EDX, #26 slot {EAX}
-// NEW (round {EDX,ECX}), #27 the zero takes EDX; the original's zero needs the round {ECX}: one request more between slot's
-// load and the zero, or the ternary's result a candidate placed in ECX.  The same ternary matches at three sites
-// (onRender, onMessage, DebriefDelegate), each with pilot in a register.  Tried: `( .. ) ? NULL :`, `(CampaignState *) 0`,
-// `!( slot >= 1 && slot <= 3 ) ?`, `slot <= 0 || slot >= 4`; `--shapes all,cacheunsafe,swapunsafe,getterlocalunsafe,
-// decrcmpunsafe --within 149-162 --climb` (55 variants): nothing.
 //@WRITTEN 0x005293ac SimGui::HudMtrCommand::setCanvasMeetsMinimumResolution
 void HudMtrCommand::setCanvasMeetsMinimumResolution(Int32 resolution)
 {
    Parent::setCanvasMeetsMinimumResolution(resolution);
    if (bool(m_resourceSets[m_canvasMeetsMinimumResolution].font)) {
       Vector<SSOrderEntry> &orders = commandOrderList(gSSOrderMenuGeneral);
       Int32 i;
       extent.x = profiles[m_canvasMeetsMinimumResolution].minimumWidth;
       for (i = 0; i < orders.size(); ++i) {
          Int32 width = m_resourceSets[m_canvasMeetsMinimumResolution].font->getStrWidth(orders[i].label) +
                        profiles[m_canvasMeetsMinimumResolution].padding.x * 2;
          if (extent.x < width) extent.x = width;
       }
       if (!gSSOrderMenuGeneral) {
          for (i = 0; i < 3; ++i) {
             if (gSSOrderMenuSquad[i]) {
-               Int32 slot = commandSquadSlots[i];
-               CampaignState *pilot = slot < 1 || slot > 3 ? 0 : gCampaignRoster.pilots[slot];
+               CampaignState *pilot = gCampaignRoster.getPilot(commandSquadSlots[i]);
                if (pilot && pilot->name) {
                   Int32 width = m_resourceSets[m_canvasMeetsMinimumResolution].font->getStrWidth(pilot->name) +
                      profiles[m_canvasMeetsMinimumResolution].padding.x * 3 +
                      m_resourceSets[m_canvasMeetsMinimumResolution].firstBitmap->getWidth();
                   if (extent.x < width) extent.x = width;
                }
             }
          }
       }
       if (profiles[m_canvasMeetsMinimumResolution].maximumWidth < extent.x)
          extent.x = profiles[m_canvasMeetsMinimumResolution].maximumWidth;
       Int32 displayed = orders.size();
       if (displayed > 10) displayed = 10;
       displayed++;
       extent.y = m_resourceSets[m_canvasMeetsMinimumResolution].font->getHeight() +
          profiles[m_canvasMeetsMinimumResolution].padding.y +
          (m_resourceSets[m_canvasMeetsMinimumResolution].font->getHeight() +
           profiles[m_canvasMeetsMinimumResolution].padding.y) * displayed + 3;
       if (!gSSOrderMenuGeneral) {
          Int32 selected = 0;
          for (i = 0; i < 3; ++i)
             if (gSSOrderMenuSquad[i]) ++selected;
          extent.y += profiles[m_canvasMeetsMinimumResolution].padding.y +
                      (m_resourceSets[m_canvasMeetsMinimumResolution].font->getHeight() +
                       profiles[m_canvasMeetsMinimumResolution].padding.y) * selected;
       }
    }
 }
 
 //@WRITTEN 0x00529634 SimGui::HudMtrCommand::onRender
 void HudMtrCommand::onRender(GFXSurface *surface, Point2I offset, const Box2I &updateRect)
 {
    Parent::onRender(surface, offset, updateRect);
    if (m_isShown && (gSSOrderMenuActive || m_isInteractive)) {
       RectI bounds(offset.x + 1, offset.y + 1,
                    offset.x + extent.x - 2, offset.y + extent.y - 2);
       surface->setHazeSource(GFX_HAZE_NONE);
       surface->setShadeSource(GFX_SHADE_NONE);
       surface->setFillMode(GFX_FILL_CONSTANT);
       surface->setAlphaSource(GFX_ALPHA_CONSTANT);
       surface->setConstantAlpha(SS_HUD_OVERLAY_OPACITY);
       if (m_layoutSettings[0] & 2)
          surface->drawRect2d_f(&bounds, HUD_COMMAND_BACKGROUND_COLOR);
       surface->setAlphaSource(GFX_ALPHA_NONE);
       GFXFont *font = m_resourceSets[m_canvasMeetsMinimumResolution].font;
       surface->drawRect2d(&bounds, HUD_COMMAND_BORDER_COLOR);
       Point2I lineStart(bounds.upperL.x, offset.y + font->getHeight() + 4);
       Point2I lineEnd(bounds.lowerR.x, lineStart.y);
       surface->drawLine2d(&lineStart, &lineEnd, HUD_COMMAND_BORDER_COLOR);
       const char *title = SimTagDictionary::getString(
          gSSOrderMenuGeneral ? IDSTR_ISSUE_ORDER : IDSTR_ISSUE_ORDER_TO);
       Point2I position((extent.x - font->getStrWidth(title)) >> 1, 1);
       position += offset;
       surface->drawText_p(font, &position, title);
       if (!gSSOrderMenuActive)
          return;
       position.x = offset.x + profiles[m_canvasMeetsMinimumResolution].padding.x;
       position.y = lineStart.y + profiles[m_canvasMeetsMinimumResolution].padding.y - 3;
       Int32 i;
       if (!gSSOrderMenuGeneral) {
          for (i = 0; i < 3; ++i) {
             if (gSSOrderMenuSquad[i]) {
-               Int32 slot = commandSquadSlots[i];
-               CampaignState *pilot = slot < 1 || slot > 3 ? 0 : gCampaignRoster.pilots[slot];
+               CampaignState *pilot = gCampaignRoster.getPilot(commandSquadSlots[i]);
... (42 more lines: git diff -W 0477f070d 7ea69efe2 -- src/game/code/ssHudMtrCommand.cpp)
```

## 37. `Vehicle::onAdd` 0x0046b534 (src/game/code/ssVehicleModule.cpp, 1372 bytes, was DIFF)

2026-12-08 15:25, merge c04366489.
- Vehicle::onAdd matches: server manager named, ghost manager from the cast stream

```diff
@@ -2653,204 +2653,162 @@ void ssTickAdvanceNetObjectSubsystems( Vehicle *vehicle, float delta )
 //---------------------------------------------------------------------------------------------
 // 0x0046b500: a sensor sweep on request (the third argument 1, where the tick passes 0) from the
 // vehicle's position, with no elapsed time.  Nothing in the image calls it.
 //@ 0x0046b500
 void Vehicle::requestSensorSweep()
 {
    ssSSUpdateSensorContacts( &sensorRecord, this, 1, transform.p, 0 );
 }
 
 //---------------------------------------------------------------------------------------------
-// OPEN: 363/408 (399 layout, 1364 of 1372 bytes).  Fixed: the owner PSC stored and then called through the member (the inline
-// setOwnerPsc spills its parameter), and with it the client test as getManager() != server.  Left: the original keeps stream and gm
-// of the ghost block in edi (mov edi,eax / mov eax,[edi+0x9e0] / mov edi,eax / mov eax,edi), ours chains them through eax.  Tried for stream/gm (with the member form): a gm local, declared then assigned, a srv local, the result straight
-// into the dynamic_cast, getNetIndex() without the cast.  Earlier: ssm try --each on every manager comparison, a grid over that test
-// x setOwnerPsc forms x the gm local x the psc cast, static inline helpers for the ghost lookup (rejected as invented), the PSC demo
-// predicates written out, bool demo fields.  2026-11-24: one `stream` local shared by the PSC lookup and the ghost block
-// (SimGroup * or Net::PacketStream *): no change.
-// OPEN (pass 2, fable): unchanged (363/408, 399 layout, 8 bytes short).  Read from the original's ghost block: the server manager
-// is a `this` temporary in ESI (ours too: a named `SimManager *server` local removes that copy, 1360 bytes, so a chained call
-// spills `this` and a named local stays in EAX), then ONE register, EDI, holds the stream and after it the ghost manager, the
-// manager loaded through EAX (`mov eax,[edi+0x9e0]; mov edi,eax`), and `parent` takes ESI.  Forms and what each gave:
-// - the whole lookup as one chain, no stream local (C cast or static_cast): manager EDI, stream ESI, `mov eax,[esi+0x9e0]` (391);
-// - `Net::GhostManager *gm = stream->getGhostManager();` initialised, or declared then assigned: the code as now (gm stays in EAX);
-// - one `SimObject *obj` for the stream and the manager with casts at the uses: the code as now; the same variable also taking
-//   resolveGhostParent's result and cast for dynamic_cast: 1372 bytes, `mov esi,eax; mov esi,[esi+0x9e0]; ..; mov eax,esi` (393);
-// - `stream` declared at the previewMode block and shared with the first block: stream ESI, `mov eax,[esi+0x9e0]` (1368, 399);
-//   with a gm local and no `parent` local: stream ESI, gm EDI `mov edi,[esi+0x9e0]; ..; mov eax,edi` (1372 bytes, 394);
-// - `psc` declared at the previewMode block: no change; no `parent` local: 394.
-// So the original's stream/manager variable outweighs EAX (it is alive over something, or is shared with another block) and is
-// distinct from `parent`; not found which.  Untested: the variable shared with `psc` of the client block.
-// OPEN (pass 3, opus): the original's dynamic_cast loads the vptr into EDX (`mov edx,[esi]`), the sign of a cast taking the
-// call's result directly.  Tried: `ghostParent = dynamic_cast<Vehicle *>( stream->getGhostManager()->resolveGhostParent( .. ) )`
-// (394, 1368 B, the cast's vptr in ECX), the same through `Net::GhostManager *gm = stream->getGhostManager();` (394: gm EDI as
-// shipped, but stream no longer in EDI and the later block's EAX/EDX/ECX rotate), with `parent` kept and gm named (as now, 399).
 #define kOnAddCleanupSetName "MissionCleanup" // ds:0x006d93b9
 #define kOnAddPlayerPscName "PlayerPSC" // ds:0x006d93c8
 #define kOnAddOrbitCameraName "orbitCamera" // ds:0x006d93d2
 
-// OPEN (pass 1, opus): 363/408 (399), 1364 against 1372 bytes.  `alloc --scratch` #67 (the dynamic_cast's vptr EAX against
-// EDX, "one request more since `mov esi,eax`") follows from 8 bytes earlier: the original keeps the server stream AND its
-// ghost manager in EDI (`mov edi,eax; mov eax,[edi+0x9e0]; mov edi,eax; mov edx,[ebx+0x50]; mov eax,edi`), ours folds both
-// into EAX.  Tried: a `Net::GhostManager *ghosts`/`gm` local before resolveGhostParent, with and without `(int)` (folded: the
-// same code), the cast on the call result with no parent local (358/394), both together (358/394).  Left: what keeps two
-// once-used pointer locals out of the copy folding (Tribes' debris.cpp names `Net::GhostManager *gm` the same way).
-// OPEN (pass 2, opus): 363/408 (399), not changed.  Read from the original (0x0046b739..0x0046b789): the server manager
-// ESI (`mov esi,eax; ..; mov eax,esi`, ours too), then stream and gm both EDI, each a candidate whose life ends AT a call
-// (gm as resolveGhostParent's `this`), so both are values the colouring keeps in a callee-saved register: in the original
-// neither is folded into the next expression as ours are.  psc of the client block is ESI there (0x0046b66e), so the
-// shared-with-psc idea of pass 2 does not fit.  No new form compiled this pass (budget); untried: getGhostManager reached
-// through a Net::PacketStream inline other than the member (none in this tree or Tribes' netPacketStream.h).
-// OPEN (1.004, opus): 1.004 0x0046cf58 is this body instruction for instruction (offsets only): no evidence.
 //@WRITTEN 0x0046b534 Vehicle::onAdd
-// OPEN (pass 3, opus): colouring: the ghost-parent block: the original keeps the stream and then its ghost manager in EDI (`mov edi,eax; mov eax,[edi+0x9e0]; mov edi,eax`).  `Net::GhostManager *gm = stream->getGhostManager();` with the call wrapped in the dynamic_cast (`ghostParent = dynamic_cast<Vehicle *>( gm->resolveGhostParent( .. ) )`) gives gm EDI (`mov edi,[eax+0x9e0]`, 1368 B against 1372, but 394 layout from 399); the stream still does not get a callee-saved register.  Tried with it: the stream as SimObject * cast at the use (394), `SimObject *parent = gm->..` (399, as now), a `SimManager *server` local (392), a dynamic_cast stream (363).
-// OPEN (pass 4, opus): 363/408 (399); --flow: same computation (470 features).  By the colouring rule (a value that dies in
-// a call's statement is refused EAX..ECX unless the call is the whole right side of an assignment of its own type), tried
-// `parent` as `SimObject *` (362/399) and `(SimNetObject *)` on the chain (363/399): the stream and gm stay folded in EAX.
 bool Vehicle::onAdd()
 {
    if( !Parent::onAdd() )                                             // 0x0046b53f / 0x0046b546
       return false;                                                   // 0x0046b548
 
    // 0x0046b54f .. 0x0046b56c.  SERVER: addToSet( this, "MissionCleanup" ).
    if( SimGame::get()->getManager( SimGame::SERVER ) == getManager() )   // 0x0046b563
       addToSet( kOnAddCleanupSetName );                               // 0x0046b56c
 
    netFlags.clear( ScopeAlways );                                     // 0x0046b571
    netFlags.set( Ghostable );                                         // 0x0046b575
 
    // 0x0046b57c .. 0x0046b5a1.  The adoption arm (owner == -1 and not a ghost).
    if( (UInt32) ownerClientId == 0xffffffff && !isGhost() )                            // 0x0046b585 / 0x0046b593
    {
       ownerClientId = (Int32) getManager()->getId();                  // 0x0046b59b
       vehicleStateFlags.set( 0x30 );                                  // 0x0046b5a1
    }
 
    // 0x0046b5a8 .. 0x0046b5d3.  [+0x5d8] bit 0 = ( [[this+0x44]+0x3c] == [this+0x314] ), the other
    // bits kept (`and edx,0xfffffffe ; or esi,edx`).
    vehicleStateFlags.set( 1, (Int32) getManager()->getId() == ownerClientId );   // 0x0046b5bc sete / 0x0046b5d3
 
    // 0x0046b5d5 .. 0x0046b5eb.  manager->addObject( [+0x318] ) ; deleteNotify( [+0x318] ).
    getManager()->addObject( weaponArray );                      // 0x0046b5e0  vtbl +0x5c
    deleteNotify( weaponArray );                                  // 0x0046b5eb
 
    // 0x0046b5f0.  A preview vehicle jumps straight to 0x0046b792.
    if( previewMode == 0 )                                          // 0x0046b5f8
    {
       // 0x0046b5fe .. 0x0046b641.  SERVER and not ours: the owning client's PlayerPacketStreamClient, found by
       // name in that client's PacketStream (a SimGroup) -- PlayerManager.cpp:2137's lookup.
       // No null test on either lookup, as shipped.
       if( getManager() == SimGame::get()->getManager( SimGame::SERVER )      // 0x0046b612
           && !vehicleStateFlags.test( 0x1 ) )                                    // 0x0046b623
       {
          SimGroup *stream = (SimGroup *) getManager()->findObject( (SimObjectId) ownerClientId );
          ownerPsc = (PlayerPacketStreamClient *) stream->findObject( kOnAddPlayerPscName );   // 0x0046b63e
       }
 
       // 0x0046b647.  CLIENT only from here to 0x0046b6eb.
       if( getManager() != SimGame::get()->getManager( SimGame::SERVER ) )    // 0x0046b65b
       {
          // 0x0046b661.  findObject by ID -- PlayerPSCId (636, the shipped id; see the
          // header).  The shipped code does not test the result.
          PlayerPacketStreamClient *psc = (PlayerPacketStreamClient *) getManager()->findObject( kOnAddPscObjectId );
          {
             ssCacheFrameTimeSeconds( psc );                           // 0x0046b672
 
             if( isLocallyOwned() )                                    // 0x0046b68e
             {
                ownerPsc = psc;                                        // 0x0046b694
                ownerPsc->ssSetControlObject( this );                  // 0x0046b69a  0x0041acac
             }
 
             // 0x0046b69f .. 0x0046b6bd.  [+0x2fd] = !psc->isServer && stream mode == Playback.
             this->inDemoPlayback = psc->ssIsPlaybackView();               // 0x0046b6a4..0x0046b6bd
 
             // 0x0046b6c3 .. 0x0046b6eb.  [+0x2fc]: recording a demo that has not started ([psc+0x85], the demo-record pending
             // byte: constructor 0x0041ac89 sets it, updateDemoRecording 0x0041b764 clears it on a recording file error).
             this->demoRecordingActive = psc->ssIsRecordPending();         // 0x0046b6c3..0x0046b6eb
          }
       }
... (88 more lines: git diff -W 290ee3457 c04366489 -- src/game/code/ssVehicleModule.cpp)
```

## 38. `SimGui::GuiIRCListBox::onRender` 0x004c6b88 (src/game/code/ssIRCListBox.cpp, 1038 bytes, was DIFF)

2026-12-08 15:25, merge c04366489.
- GuiIRCListBox::onRender matches: font declared at its use (scope label)

```diff
@@ -34,92 +34,81 @@ GuiIRCListBox::~GuiIRCListBox()
 //@WRITTEN 0x004c6b80 SimGui::GuiIRCListBox::setField_0x300
 void GuiIRCListBox::setField_0x300(Int32 kind)
 {
    m_listKind = kind;
 }
 
 // onRender -- 0x004c6b88 (slot 30).  Nothing without entries.  The visible rows are the update rectangle's, clamped to the list; each
 // is drawn at row height steps from the offset: the selected row filled (0xed with the focus, 0xee active, 0xf1 otherwise), an icon
 // at 5 and an overlay at 0x11 if the row has them, then the text at 12 pixels per list kind in (the "Status" row shows the
 // string with tag 0x20f76).  Every row but the selected one gets a line under it (0xf0) while it is inside the update rectangle.
-// OPEN (pass 2, opus): 343/346 (344 layout). Left: the text point's pt.set: the original does `add eax,5` before `add edx,ecx` (y's
-// textVPosDelta), ours after. Tried: the x sum in five orders and parenthesisations, `textVPosDelta + cell.y + 4`, `( textVPosDelta + 4 )`, --probe.
-// OPEN (pass 3, opus): unchanged, 344/346: the original finishes both sums and then stores x and y; ours stores x between.
-// Tried: `pt.x = ..; pt.y = ..;` (324), `pt = Point2I( .. )` (335), six orders of both sums (all the same output as now).
-// OPEN (pass 4, opus): 344/346, a schedule difference (the x store between the two sums), no scratch register differs.  Tried:
-// `pt( .. )` (the same output), `Point2I tp( .. ); pt = tp;` (340 layout, 1050 B).
-// OPEN (colouring pass, opus, 2026-12-02): not a colouring difference: the hunks are a scratch register or one instruction scheduled a place off (layout diff read only; alloc not run).
-// OPEN (pass 5, opus): order: 0x004c6df3: scheduler.  `-O-S` ours emits x's whole sum, y's sum, then both stores (the
-// order the original's code also implies), and the window runs from the overlay call's end label to the `jne` (a barrier:
-// no carried state); no declaring block inside it.  Tried: `GFXFont *font;` at the loop body's top, at the function's top,
-// with `int i;` C style (344, the same); `textVPosDelta + cell.y + 4` (342); separate `pt.x =`/`pt.y =` (324).
 //@WRITTEN 0x004c6b88 SimGui::GuiIRCListBox::onRender
 void GuiIRCListBox::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
 {
    if( !entries.size() )
       return;
    int top    = updateRect.fMin.y - offset.y;
    int bottom = updateRect.fMax.y - offset.y;
    int first  = top / rowHeight;
    int last   = bottom / rowHeight;
    if( first >= entries.size() )
       first = entries.size() - 1;
    if( entries.size() <= last )
       last = entries.size() - 1;
 
    Resource<GFXBitmap> bmp;
    Point2I cell( offset.x, offset.y );
    cell.y += first * rowHeight;
    Point2I pt;
    Point2I pt2;
 
    for( int i = first; i <= last; i++ )
    {
       if( i == selected )
       {
          int color;
          if( root->getFirstResponder() == this )
             color = 0xed;
          else if( active )
             color = 0xee;
          else
             color = 0xf1;
          pt.set( cell.x + 2, cell.y + 1 );
          sfc->drawRect2d( &RectI( pt.x, pt.y, updateRect.fMax.x - 2, cell.y + rowHeight - 1 ), color );
       }
-      GFXFont *font;
       if( m_rowIcons[ i ] )
       {
          pt.set( cell.x + 5, cell.y + textVPosDelta + 9 );
          bmp = SimResource::loadByTag( manager, m_rowIcons[ i ], true );
          sfc->drawBitmap2d( bmp, &pt, GFX_FLIP_NONE );
       }
       if( m_rowOverlays[ i ] )
       {
          pt.set( cell.x + 0x11, cell.y + textVPosDelta + 9 );
          bmp = SimResource::loadByTag( manager, m_rowOverlays[ i ], true );
          sfc->drawBitmap2d( bmp, &pt, GFX_FLIP_NONE );
       }
       pt.set( cell.x + m_listKind * 12 + 5, cell.y + textVPosDelta + 4 );
+      GFXFont *font;
       if( i == selected && this == root->getFirstResponder() )
          font = hFontHL;
       else if( active )
          font = hFont;
       else
          font = hFontDisabled;
       if( bool( hFontHL ) && entries[ i ].text )
       {
          if( !strcmp( entries[ i ].text, "Status" ) )
             sfc->drawText_p( font, &pt, SimTagDictionary::getString( IDSTR_ADN_STATUS ) );
          else
             sfc->drawText_p( font, &pt, entries[ i ].text );
       }
       cell.y += rowHeight;
       pt = cell;
       pt.y--;
       pt2.set( updateRect.fMax.x - 1, pt.y );
       if( i != selected && updateRect.fMax.y > pt.y )
          sfc->drawLine2d( &pt, &pt2, 0xf0 );
    }
 }
 
 //@WRITTEN 0x004c6f98 SimGui::GuiIRCListBox::addListRowWithData
```

## 39. `SimGui::HudMtrRadar::onRender` 0x00519b8c (src/engine/SimGui/code/ssHudMtrRadar.cpp, 2552 bytes, was DIFF)

2026-12-08 15:25, merge c04366489.
- HudMtrRadar::onRender matches: Vehicle::getThrottle, turret arm as if/else, slope 0.93 - 0.87

```diff
@@ -1301,203 +1307,149 @@ void HudMtrRadar::renderRotatedIndicator( GFXSurface *surface, Int32 color, Poin
 //---------------------------------------------------------------------------------------------
 // 0x00519b8c, 2520 B, slot 30.  The in-mission sensor radar.  The bitmap of the layout word's mode (the layout word 2 and 4 pick the
 // second and third bitmap of the array) is drawn at the control's origin shifted by the frame's offset; while a highlight phase runs
 // that is all (the on or off frame).  Otherwise the meter's outline, then, for a shown meter with a watched vehicle: the vehicle's
 // heading, the translucent bitmap, and, with a working sensor, the rotating bezel, the caption (the sensor mode's tag and the range),
 // the sweep needle, the contact markers, the bearing pips of the ordered and the tracked target (the tracked one coloured by the
 // team of its object type) and, on the blink tick, a four-sample average of the vehicle's speed; then the speed text, the reactor
 // level bar and the control axis' linear bar.
 //@WRITTEN 0x00519b8c SimGui::HudMtrRadar::onRender
 void HudMtrRadar::onRender( GFXSurface *surface, Point2I offset, const Box2I &updateRect )
 {
    updateTeamColorIndex( surface );                                        // 0x00519ba3
    Point2I at( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].frame.c8,
                offset.y + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].frame.c9 );   // 0x00519ba8..0x00519bfd
    Int32 mode = 0;                                                         // 0x00519bfb
    if( m_layoutSettings[ 0 ] == 2 )                                        // 0x00519c03
       mode = 1;                                                            // 0x00519c0e
    if( m_layoutSettings[ 0 ] == 4 )                                        // 0x00519c15
       mode = 2;                                                            // 0x00519c20
    GFXBitmap *bitmap = m_bitmaps[ m_canvasMeetsMinimumResolution ]->getBitmap( mode );   // 0x00519c27..0x00519c6d
    if( phaseTick() )                                                       // 0x00519c70  slot +0x13c
    {
       if( m_phaseMode == 1 )                                               // 0x00519c7e
          drawHighlightOnPhase( surface, at );                              // 0x00519c9b
       else
          drawHighlightOffPhase( surface, at );                             // 0x00519cb9
       return;
    }
    Parent::onRender( surface, offset, updateRect );                        // 0x00519cc3..0x00519cda  0x00516118
    if( !m_isShown || !m_watchedVehicle )                                   // 0x00519cdf..0x00519cf5
       return;
    refreshHud();                                                           // 0x00519cff  slot +0x138
    float heading = ssAiComputeHeadingFromVector( &m_watchedVehicle->transform );   // 0x00519d05..0x00519d15
    if( heading < 0.0f )                                                    // 0x00519d18
       heading += HUD_RADAR_HEADING_TURN;                                   // 0x00519d26
    float cosine = cos( heading );                                          // 0x00519d3b
    float sine = sin( heading );                                            // 0x00519d4f
    surface->setAlphaSource( GFX_ALPHA_CONSTANT );                          // 0x00519d57..0x00519d64
    surface->setConstantAlpha( HUD_RADAR_BITMAP_ALPHA );                    // 0x00519d67..0x00519d71
    surface->drawBitmap2d( bitmap, &at, GFX_FLIP_NONE );                    // 0x00519d74..0x00519d87
    surface->setAlphaSource( GFX_ALPHA_NONE );                              // 0x00519d8a
    surface->setHazeSource( GFX_HAZE_NONE );                                // 0x00519d94
    surface->setShadeSource( GFX_SHADE_NONE );                              // 0x00519da1
    surface->setAlphaSource( GFX_ALPHA_NONE );                              // 0x00519dae
    surface->setFillMode( GFX_FILL_CONSTANT );                              // 0x00519db8
    if( m_watchedVehicle->sensorRecord.boundComponentId() && !m_watchedVehicle->sensorRecord.isDisabled() )   // 0x00519dcd..0x00519e0a
    {
       drawRotatedHudGauge( surface, at, heading );                         // 0x00519e10..0x00519e27
       char caption[ 200 ];
       const char *label = SimTagDictionary::getString( manager, m_watchedVehicle->sensorRecord.getMode() == 0 ? IDSTR_RADAR_ACTIVE : IDSTR_RADAR_PASSIVE );   // 0x00519e2c..0x00519e54
       sprintf( caption, HUD_RADAR_CAPTION_FORMAT, label, (double) m_range );   // 0x00519e57..0x00519e78
       Point2I captionAt = gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].frame.captionAnchor;   // 0x00519e7b..0x00519ea3
       captionAt.x += at.x;                                                 // 0x00519ea6
       captionAt.y += at.y;                                                 // 0x00519eac
       captionAt.x -= m_resourceSets[ m_canvasMeetsMinimumResolution ].font->getStrWidth( caption ) >> 1;   // 0x00519eb2..0x00519ed2
       surface->drawText_p( m_resourceSets[ m_canvasMeetsMinimumResolution ].font, &captionAt, caption );   // 0x00519ed5..0x00519f0c
       updateRotatedBitmapCorners( m_watchedVehicle->updateScopeRangeExtents(), m_watchedVehicle->getHeading() );   // 0x00519f0f..0x00519f36
       drawThreeSegmentIndicator( surface, at );                            // 0x00519f3b
       renderCenteredBitmap( surface, at );                                 // 0x00519f54
       drawTargetHudOverlay( surface, at, cosine, sine );                   // 0x00519f6d
       ESNavMarker *order = ssRefreshOrderTargetEntry( m_watchedVehicle );  // 0x00519f8c
       if( order )                                                          // 0x00519f97
       {
          Point3F offsetToOrder = order->getTransform().p;                       // 0x00519f9f..0x00519fb8
          offsetToOrder -= m_watchedVehicle->transform.p;                   // 0x00519fbe..0x00519ff0
          float bearing = ( offsetToOrder.x == 0.0f && offsetToOrder.y == 0.0f ) ? 0.0f
                          : m_atan( offsetToOrder.x, offsetToOrder.y );   // 0x00519ff5..0x0051a04b
          bearing = HUD_RADAR_QUARTER_TURN - bearing + heading;             // 0x0051a04e..0x0051a062
          drawRotatedHudGauge2( surface, HUD_RADAR_ORDER_PIP_COLOR, at, bearing );   // 0x0051a065..0x0051a079
       }
       SimObject *target = m_watchedVehicle->trackedTarget;                 // 0x0051a07e..0x0051a084
       if( target )                                                         // 0x0051a08a
       {
          Point2F toTarget = static_cast<SimCollideable *>( target )->getTransform().p;   // 0x0051a092..0x0051a0a0
          toTarget -= m_watchedVehicle->transform.p;                        // 0x0051a0a3..0x0051a0be
          float distance = m_hyp( toTarget.x, toTarget.y );                 // 0x0051a0bf..0x0051a0e5
          float azimuth = ( toTarget.x < distance ) ? m_acos( toTarget.x / distance ) : 0.0f;   // 0x0051a0e8..0x0051a115
          if( toTarget.y < 0.0f )                                           // 0x0051a118..0x0051a124
             azimuth = HUD_RADAR_FULL_TURN_RADIANS - azimuth;               // 0x0051a126
          azimuth -= HUD_RADAR_TRACK_OFFSET;                       // 0x0051a132..0x0051a13e
          Int32 team;                                                       // the target's team by its kind, 0x0051a141..0x0051a1dd
          switch( target->getType() & HUD_CONTACT_TYPE_MASK )
          {
             case HUD_CONTACT_TYPE_VEHICLE_B:
             case HUD_CONTACT_TYPE_VEHICLE_C:
             case HUD_CONTACT_TYPE_VEHICLE_D:
             case HUD_CONTACT_TYPE_VEHICLE_A:
                team = static_cast<Vehicle *>( target )->team;
                break;
             case HUD_CONTACT_TYPE_SHAPE:
                team = static_cast<StaticShape *>( target )->teamMask;
                break;
             case HUD_CONTACT_TYPE_INTERIOR:
                team = static_cast<StaticInterior *>( target )->team;
                break;
             default:
             {
                SSTargetQuery494Reply query;
                query.type = HUD_CONTACT_TARGET_QUERY;
                query.teamMask = 0;
                query.definitionBase = 0;
                query.displayText = 0;
                target->processQuery( &query );
                team = query.teamMask;
             }
          }
          Int32 teamColor;
          switch( team )                                                    // 0x0051a1dd..0x0051a1e2
          {
             case 1:  teamColor = HUD_TEAM_COLOR_FIRST;     break;          // 0x0051a20d
             case 2:  teamColor = HUD_TEAM_COLOR_FIRST + 1; break;          // 0x0051a216
             case 4:  teamColor = HUD_TEAM_COLOR_FIRST + 2; break;          // 0x0051a21f
             case 8:  teamColor = HUD_TEAM_COLOR_FIRST + 3; break;          // 0x0051a228
             case 0:  teamColor = HUD_TEAM_COLOR_NEUTRAL;   break;          // 0x0051a231
          }
          Int32 color;
          if( g_ssTeamsEnabled )                                            // 0x0051a238
             color = ( target->getType() & HUD_BLIP_TYPE_TEAMED ) ? teamColor : HUD_TEAM_COLOR_NEUTRAL;   // 0x0051a242..0x0051a265
          else if( target->getType() & HUD_BLIP_TYPE_VEHICLE_LIKE )         // 0x0051a267..0x0051a287
... (88 more lines: git diff -W 290ee3457 c04366489 -- src/engine/SimGui/code/ssHudMtrRadar.cpp)
```

## 40. `SimGui::GuiVehCustController::updateVehicleStatsDisplay` 0x004f22d8 (src/game/code/ssVehCustController.cpp, 1696 bytes, was DIFF)

2026-12-08 14:27, merge 4e22b7a8e.
- updateVehicleStatsDisplay matches: the mass limit applied through a by-value member inline

```diff
@@ -783,290 +783,263 @@ void GuiVehCustController::resetPlayerListState()
 //@WRITTEN 0x004f1b78 GuiVehCustController::refreshVehicleConfigDisplay
 void GuiVehCustController::refreshVehicleConfigDisplay()
 {
    setUpdate();
    Point2I rowPosition( GUI_VEHICLE_ROW_LEFT_OFFSET, m_vehicleRowTopOffset + GUI_VEHICLE_ROW_TOP_OFFSET );
 
    bool refreshEnabled = gCampaignRoster.saveGameLoaded
       || root->getContentControl()->getTag() != IDGUI_WAIT_ROOM
       || !g_ssVehicleReserialise;
 
    Int32 mountCount = m_selectedSlotVehicle ? m_selectedSlotVehicle->vehicleDefinition->mountPointDefinitions.size() : 0;
    Int32 fallbackIndex;
    GuiButton *text;
    Int32 tag;
    for( tag = IDVCZ_VEH_BTN_SPECIAL_1, fallbackIndex = 1; tag <= GUI_VEHICLE_COMPONENT_SLOT_LAST_TAG; ++tag )
    {
       text = dynamic_cast<GuiButton *>( findControlWithTag( tag ) );
       if( text )
       {
          const bool active = m_selectedSlotVehicle && tag - IDVCZ_VEH_BTN_SPECIAL_1 < mountCount;
          text->setVisible( active );
          text->active = active && refreshEnabled;
          text->position = rowPosition;
          if( active )
             rowPosition.y += m_vehicleRowSpacingAdjustment + GUI_VEHICLE_ROW_SPACING_BASE;
          if( m_selectedSlotVehicle && active )
          {
             MountPoint *slot = ssMountSlot( m_selectedSlotVehicle, tag - IDVCZ_VEH_BTN_SPECIAL_1 );
             Int32 descTag = ssDescribeSingleMountedType( slot );
             const char *name = SimTagDictionary::getString( manager, descTag );
             if( !name )
             {
                const char *format = SimTagDictionary::getString( manager, IDSTR_V_SPECIAL );
                char rowName[ 80 ];
                sprintf( rowName, format, fallbackIndex++ );
                text->setText( rowName );
             }
             else
                text->setText( name );
 
             SSComponent *component = findRegistryEntryByKey( slot->code );
             const char *componentName = SimTagDictionary::getString( manager, IDSTR_ADN_NONE );
             if( component )
                componentName = SimTagDictionary::getString( manager, component->secondLabelTag );
             setGuiButtonSecondaryText( text, componentName );
 
             if( slot->desc )
             {
                switch( slot->desc->sizeClass )
                {
                   case 0: setGuiButtonSizeDisplayName( text, "s" ); break;
                   case 1: setGuiButtonSizeDisplayName( text, "m" ); break;
                   case 2: setGuiButtonSizeDisplayName( text, "l" ); break;
                   case 3: setGuiButtonSizeDisplayName( text, "x" ); break;
                }
             }
          }
       }
    }
 
    WeaponArray *weapons = m_selectedSlotVehicle ? m_selectedSlotVehicle->weaponArray : 0;
    Int32 weaponCount = weapons ? weapons->mounts.size() : 0;
    for( tag = IDVCZ_VEH_BTN_MOUNT_1; tag <= GUI_VEHICLE_WEAPON_SLOT_LAST_TAG; ++tag )
    {
       text = dynamic_cast<GuiButton *>( findControlWithTag( tag ) );
       if( text )
       {
          const bool active = m_selectedSlotVehicle && tag - IDVCZ_VEH_BTN_MOUNT_1 < weaponCount;
          text->setVisible( active );
          text->active = active && refreshEnabled;
          text->position = rowPosition;
          if( active )
             rowPosition.y += m_vehicleRowSpacingAdjustment + GUI_VEHICLE_ROW_SPACING_BASE;
          if( m_selectedSlotVehicle && active )
          {
             const char *name = SimTagDictionary::getString( manager, IDSTR_ADN_NONE );
             Weapon *weapon = weapons->mountedItem( tag - IDVCZ_VEH_BTN_MOUNT_1 );
             if( weapon )
             {
                SSWeaponTypeDefinition *type = ssTickFindGlobalTypeById( weapon->typeId );
                if( type )
                   name = SimTagDictionary::getString( manager, type->longNameTag );
             }
             setGuiButtonSecondaryText( text, name );
 
             HardPoint *slot = weapons->mountAt( tag - IDVCZ_VEH_BTN_MOUNT_1 );
             Int32 size = slot->mount.descriptor->sizeClass;
             switch( size )
             {
                case 0: setGuiButtonSizeDisplayName( text, "s" ); break;
                case 1: setGuiButtonSizeDisplayName( text, "m" ); break;
                case 2: setGuiButtonSizeDisplayName( text, "l" ); break;
                case 3: setGuiButtonSizeDisplayName( text, "x" ); break;
             }
          }
       }
    }
 
    text = dynamic_cast<GuiButton *>( findControlWithTag( IDVCZ_VEH_BTN_SKIN ) );
    if( text )
    {
       const bool active = m_selectedSlotVehicle != 0;
       text->setVisible( active );
       text->active = active && refreshEnabled;
       text->position = rowPosition;
       if( active )
          rowPosition.y += m_vehicleRowSpacingAdjustment + GUI_VEHICLE_ROW_SPACING_BASE;
       if( m_selectedSlotVehicle && active )
       {
          SSTargetQuery494Reply query;
          query.type = SS_QUERY_TARGET_494;
          query.teamMask = 0;
          query.definitionBase = 0;
          query.displayText = 0;
          m_selectedSlotVehicle->processQuery( &query );
          char display[ 256 ];
          ESShapeInstance *shape = static_cast<ESShapeInstance *>( query.shapeInstance );
          if( shape->shapeHasTextureOverride() )
          {
... (174 more lines: git diff -W f89998015 4e22b7a8e -- src/game/code/ssVehCustController.cpp)
```

## 41. `PlayerManager::handleTargetedVehicleEvent` 0x00420f60 (src/game/code/PlayerManager.cpp, 1512 bytes, was DIFF)

2026-12-08 14:25, merge f89998015.
- handleTargetedVehicleEvent: MATCH with a named resume and one team-caps gate

```diff
@@ -2124,171 +2124,147 @@ void PlayerManager::showNextPriorityMessage()
 // The two latches an inline test reads together (0x0042124f..0x00421267): not destroyed ([v+0x210]) and not a preview vehicle ([v+0x430]).
 static inline bool vehicleHasNoGate( Vehicle *v )
 {
    return v->destructionState == 0 && v->previewMode == 0;
 }
 
 // 0x00420f60, 1512 B: the server's answer to a PlayerReadyEvent (0x456), EAX = the manager, EDX = the event.  A ready request is judged against
 // the loadout the player stored (the 0x457 select event): the spawn cap (refusal 3), a stored loadout that loads (2), the server's stat caps (2),
 // the definition's permission bytes (4) and, with teams on, the team's combined caps (1).  The ready flag is then set on the player's rep and the
 // mission started: with drop-in allowed a ready player with a vehicle that is neither destroyed nor in preview gets a PlayerResumeEvent (0x462), everyone
 // else the start hook; without drop-in, the hook runs for every client once all are ready and the clock is armed.  Last, every client is told
 // the outcome in a PlayerReadyEvent whose +0x28 carries the refusal code.
-// OPEN: the unnamed-new post at 0x004213a5 leaves the event in eax at the join (`mov eax,edi` on both arms, then `mov edx,eax`), ours
-// moves edi to edx; the same shift (eax/edx/ecx rotated) then runs through the tail (invokeOnMissionStart arg, ready tests); tried:
-// named SimEvent/PlayerResumeEvent local, one shared local for both sites, assignment inside the argument, (SimEvent *) cast,
-// getManager(), a block-local declared then assigned, the first site's local as SimEvent * (all 404 or a frame 8 larger).
-// OPEN (pass 2, opus): --flow's `only original: CALL loadPersistentFromMemory( .. ) + 0x418 ..` lines are the arguments of the
-// ssVehicleStatsFitCaps call, set aside on our side only (its referent unresolved): noise, the computation is the same.  A
-// block-local `PlayerResumeEvent *resume = new ..; manager->postCurrentEvent( resume );` at the second site puts the whole tail
-// right (dist 86 -> 37) but frames 8 more (350 exact) and moves the rotation into the team loop, where the original reuses
-// playerReps[ i ] (EAX) from the id test for the team test (`mov edx,[base]` dead, then `mov al,[eax+0xa4]`) and ours reloads
-// it.  One `resume` for both sites at function level (before/after allReady, after dropInArm): 342-374 exact.  The sweep's
-// chain (`arm = true;` after the start loop) is not the original's order (the store precedes `xor esi,esi`).
-// OPEN (pass 3, opus): tried together: site one as `manager->postCurrentEvent( new PlayerResumeEvent( .. ) )` and site two as a
-// block-local `PlayerResumeEvent *resume` (or `SimEvent *`): 317 exact / 402, 1508 B, dist 45; site one unnamed alone: 340 / 402.
-// OPEN (pass 4, opus): 381/425 (404), unchanged.  The original's site two is a NAMED local in EAX (`mov eax,edi` on both
-// arms of the new's null test, then `mov edx,eax`), site one's homed at [esp+0x1c]: with `{ PlayerResumeEvent *resume =
-// new PlayerResumeEvent( playerReps[ i ]->id ); manager->postCurrentEvent( resume ); }` at site two (`SimEvent *`, declared
-// then assigned: the same) the frame agrees slot by slot (`--frame`), the tail is the original's, dist 86 -> 37, but 351 exact
-// / 404 layout, 1516 B: only the team loop's shared `playerReps[ i ]` (@temp31, 2.03, now cut) is left.  `--against
-// --solve` on that body: MATCH if `arm` (#30, 3.01) ranks below the site-one ctor's `<temp>` (#32, 2.01): "1.00 too heavy",
-// i.e. one counted use of `arm` fewer (or arm not a candidate).  Tried on that body: `else if( allReady ) { if(
-// !missionStarted ) { arm = true; .. } }`, the else as a block with the `if` inside, `bool arm; arm = false;` (all the same
-// code).  Not kept (layout 404 both ways, the size 4 over instead of 4 short); the next pass starts from that body.
-// OPEN (pass 5, opus): 381/425 (404); --flow: same computation (494 features).  Read only this pass (budget went to the
-// functions after it); pass 4's lead (`arm` one counted use lighter on the resume-local body) is untested beyond its list.
 //@WRITTEN 0x00420f60 PlayerManager::handleTargetedVehicleEvent
 void PlayerManager::handleTargetedVehicleEvent( const PlayerReadyEvent *event )
 {
    Int32 i;
    VehicleDefinition *definition;
    PlayerRep *rep = findEntryById( event->playerId );                       // 0x00420f74
    Int32 result = 0;                                                            // [esp+4]
    if( !rep )
       return;
 
    bool ready = event->ready;                                                   // bl, 0x00420f8c
    if( ready && ssSpawnLimit && rep->spawnsUsed >= ssSpawnLimit )                  // 0x00420f93 ds:0x006cacc8
    {
       result = 3;
       ready = false;
    }
    if( ready && ( !rep->vehicleBlobSize || !rep->vehicleBlob ) )                            // 0x00420fba
    {
       result = 2;
       ready = false;
    }
    if( ready )                                                                  // 0x00420fd8
    {
       Vehicle *vehicle = (Vehicle *) loadPersistentFromMemory( rep->vehicleBlobSize, rep->vehicleBlob );   // 0x00420fec
       if( !vehicle )
       {
          result = 2;
          ready = false;
       }
       else
       {
          if( !updateVehicleStatValue( vehicle, (float) g_ssMaxTechLevel, g_ssMaxMass, g_ssMaxCombatValue ) )   // 0x00421028
          {
             result = 2;
             ready = false;
          }
          else
          {
             definition = ssVehicleDefShippedRecord( vehicle->definitionId );   // 0x00421047
             if( !definition || !definition->allowed || !definition->pilotable0D || definition->restricted )
             {
                result = 4;
                ready = false;
             }
          }
 
-         if( ready && g_ssTeamsEnabled )                                        // 0x00421072, ds:0x006cace8
+         if( ready && g_ssTeamsEnabled && ( g_ssTeamCombatCap != 0.0f || g_ssTeamMassCap != 0.0f ) )   // 0x00421072, 0x00421087
          {
-            if( g_ssTeamCombatCap != 0.0f || g_ssTeamMassCap != 0.0f )        // 0x00421087
+            float combatTotal = 0.0f;                                        // [esp+0xc]
+            float massTotal = 0.0f;                                          // [esp+0x10]
+            for( i = 0; i < playerReps.size(); i++ )                     // 0x004210b9
             {
-               float combatTotal = 0.0f;                                        // [esp+0xc]
-               float massTotal = 0.0f;                                          // [esp+0x10]
-               for( i = 0; i < playerReps.size(); i++ )                     // 0x004210b9
+               if( playerReps[ i ]->id != rep->id && playerReps[ i ]->team == rep->team )   // 0x004210c0..0x004210e9
                {
-                  if( playerReps[ i ]->id != rep->id && playerReps[ i ]->team == rep->team )   // 0x004210c0..0x004210e9
+                  if( playerReps[ i ]->vehicleBlobSize && playerReps[ i ]->vehicleBlob )   // 0x004210ef..0x00421113
                   {
-                     if( playerReps[ i ]->vehicleBlobSize && playerReps[ i ]->vehicleBlob )   // 0x004210ef..0x00421113
+                     Vehicle *mate = (Vehicle *) loadPersistentFromMemory( playerReps[ i ]->vehicleBlobSize, playerReps[ i ]->vehicleBlob );   // 0x00421133
+                     if( mate )                                              // 0x00421140
                      {
-                        Vehicle *mate = (Vehicle *) loadPersistentFromMemory( playerReps[ i ]->vehicleBlobSize, playerReps[ i ]->vehicleBlob );   // 0x00421133
-                        if( mate )                                              // 0x00421140
-                        {
-                           combatTotal += mate->totalCombatValue;               // 0x00421148
-                           massTotal += mate->totalMass;                        // 0x0042115a
-                           delete mate;                                         // 0x0042117b call [ecx+0x1c], flag 3
-                        }
+                        combatTotal += mate->totalCombatValue;               // 0x00421148
+                        massTotal += mate->totalMass;                        // 0x0042115a
+                        delete mate;                                         // 0x0042117b call [ecx+0x1c], flag 3
                      }
                   }
                }
-               if( !ssVehicleStatsFitCaps( vehicle, g_ssTeamMassCap, massTotal, g_ssTeamCombatCap, combatTotal ) )   // 0x004211a5
-               {
-                  result = 1;
-                  ready = false;
... (72 more lines: git diff -W ba02e16d1 f89998015 -- src/game/code/PlayerManager.cpp)
```

## 42. `SSAiTaskOwner::updateOwnerRelativeGeometry` 0x0042d80c (src/game/code/aiManeuverFiring.cpp, 1764 bytes, was DIFF)

2026-12-08 12:33, merge ba02e16d1.
- updateOwnerRelativeGeometry: SSAiTaskOwner member, named detent: MATCH

```diff
@@ -3659,289 +3659,265 @@ void ssAiInitManeuverStateDefaults( void *t, UInt8 go )
 //---------------------------------------------------------------------------------------------
 // 0x0042ca8c  updateManeuverStateAndTarget    3456 B, 746 instructions, bare `ret` at 0x0042d802.
 //
 // __fastcall( EAX = task, DL = go ).  DL is saved at 0x0042ca95 and read by arms 1-4.
 // `cmp 4 ; ja <ret>` on [t+0xe8] and a FIVE-entry table at ds:0x0042cab7..0x0042cacb (20 bytes,
 // read from the image: 0x0042cacb, 0x0042cfd4, 0x0042d328, 0x0042d5b3, 0x0042d711).  The first
 // arm's target is the first byte after the table, so the arm count closes.
 //
 // Arm 0 jumps to arm 1's HEAD when 0x0042b900 is true (0x0042cad4 `jne 0x0042cfd4`), so arm 1's
 // `go` test and its second 0x0042b900 call run again -- written as a fall-through for that reason.
 //---------------------------------------------------------------------------------------------
 //@ 0x0042ca8c
 void SSAiTaskOwner::updateManeuverStateAndTarget( UInt8 go )
 {
    flags.engage = 0;
 
    switch( (UInt32) stateBlock.subState )
    {
       case 0:
          if( !ssAiTargetFacesAwayFromOwner( this ) )
          {
             // Pick the nearer of the two points abeam the target at the current range.
             Point3F P;
             float r = p1ClampRange( m_distf( profile.owner->transform.p, targetBlock.target->transform.p ) );
             if( targetBlock.targetFlag )
             {
                m_mul( profile.owner->transform.p, targetBlock.target->invTransform, &P );
                AngleF a = ((Tank *) targetBlock.target)->hullHeading;
                float c = m_cos( a ) * r;
                float s = m_sin( a ) * r;
                Point3F A( -c, -s, 0.0f );
                Point3F B( c, s, 0.0f );
                if( m_distf( A, P ) < m_distf( B, P ) )
                {
                   targetBlock.leadOffset = A;
                   stateBlock.side = 0;
                }
                else
                {
                   targetBlock.leadOffset = B;
                   stateBlock.side = 1;
                }
             }
             else
             {
                Point3F A( -r, 0.0f, 0.0f );
                Point3F B( r, 0.0f, 0.0f );
                m_mul( profile.owner->transform.p, targetBlock.target->invTransform, &P );
                targetBlock.leadOffset = ( m_distf( A, P ) < m_distf( B, P ) ) ? A : B;
             }
 
             stamps.taskType   = 1;
             stamps.mode       = 2;
             nav.throttleIndex = 3;
             stateBlock.subState  = 1;
             break;
          }
          // a target facing away goes straight to the orbit
 
       case 1:
          if( go || ssAiTargetFacesAwayFromOwner( this ) )
          {
             stamps.taskType  = 1;
             stamps.mode      = 2;
             stateBlock.subState = 2;
 
             AngleF ang = targetBlock.orbitAngle;
             if( targetBlock.targetFlag )
                ang += ((Tank *) targetBlock.target)->hullHeading;
 
             float r = p1ClampRange( m_distf( profile.owner->transform.p, targetBlock.target->transform.p ) );
             targetBlock.leadOffset.set( m_cos( ang ) * r, m_sin( ang ) * r, 0.0f );
          }
          else if( targetBlock.targetFlag )
          {
             float r = p1ClampRange( m_distf( profile.owner->transform.p, targetBlock.target->transform.p ) );
             AngleF a = ((Tank *) targetBlock.target)->hullHeading;
             if( stateBlock.side == 0 )
                targetBlock.leadOffset.set( m_cos( a ) * -r, m_sin( a ) * -r, 0.0f );
             else
                targetBlock.leadOffset.set( m_cos( a ) * r, m_sin( a ) * r, 0.0f );
 
             // The offset, through the target's transform, becomes the goal.
             m_mul( targetBlock.leadOffset, targetBlock.target->transform, &nav.goal );
          }
          break;
 
       case 2:
          if( go )
          {
             faceTarget();
             stamps.taskType  = 1;
             stamps.mode      = 4;
             stateBlock.subState = 3;
          }
          else if( targetBlock.targetFlag )
          {
             AngleF ang = targetBlock.orbitAngle;
             ang += ((Tank *) targetBlock.target)->hullHeading;
 
             float r = p1ClampRange( m_distf( profile.owner->transform.p, targetBlock.target->transform.p ) );
             targetBlock.leadOffset.set( m_cos( ang ) * r, m_sin( ang ) * r, 0.0f );
             m_mul( targetBlock.leadOffset, targetBlock.target->transform, &nav.goal );
          }
          break;
 
       case 3:
          if( go )
          {
             throttle = 0.0f;
             steer    = 0.0f;
             ssAiPushPreviousTaskTarget( this, 5, 0 );
             {
                LocalNavigationArrivedEvent ev( SS_AI_TASK_EVENT_455, approach.eventPayload );
                profile.owner->processEvent( &ev );
             }
             stamps.mode      = 2;
             stateBlock.subState = 4;
          }
... (211 more lines: git diff -W ff3639c40 ba02e16d1 -- src/game/code/aiManeuverFiring.cpp)
```

## 43. `SimGui::GuiCompList::setSelected` 0x004ebc60 (src/game/code/ssGuiCompList.cpp, 3817 bytes, was DIFF)

2026-12-08 12:33, merge ba02e16d1.
- GuiCompList::setSelected: bar one through setEnabled, warning reuses name

```diff
@@ -665,336 +665,307 @@ void GuiCompList::inspectWrite( Inspect *insp )
 //@WRITTEN 0x004ebc00 SimGui::GuiCompList::inspectRead
 void GuiCompList::inspectRead( Inspect *insp )
 {
    Parent::inspectRead( insp );
    insp->read( IDITG_ENUMERATE_LIST, cellSize );
    insp->read( IDITG_SBAR_DYNAMIC, m_availabilityGate );
 }
 
-// OPEN: 1110 of 1114 (1112 layout-blind).  The four SimpleText controls share one `label` pointer, as the three status bars share `stat`;
-// with four pointers the late ones spilled and pushed oldIsComponent/oldComponent/oldWeapon about.  Left: the first tech-level bar's
-// `!oversize` movsx uses eax in the original, ecx in ours (tried `== false`, `?:`, `bool( )` casts, the statement split, --probe: no
-// hit; also setEnabled( !oversize ), == 0 / == false, ?:, (bool)/(UInt8)/(Int32) casts, a named bool, 1 - oversize, oversize ^ 1,
-// the four statements on their own lines: none better; GuiIRCChannelPropsControl's fix, a by-value inline setter, is not it here
-// (setEnabled leaves the one-byte stack temporary bars two and three have).  The same
-// pattern -- the original computes the bool into eax before `mov eax,obj` for the next call, ours hoists the move -- is
-// GuiIRCChannelPropsControl::onWake's last difference); and the string pool starts 2 bytes late: our object has ".sae" (simAction.h's default argument) first where the original module
-// has "%d" -- that module is GuiCompList as a whole (ssGuiCompListQuota/Render, part of ssShellControls and this file), so the
-// two literals settle when those files are one.  Round 75: an inline with the setUpdate inside (TextWrap::enable's shape, the
-// lesson's GuiButton::setMode) gives the one-byte temporary bars two and three have, so it is not bar one's form either.
-// OPEN (pass 2, opus): read at 0x004ec17d: bar one is `movsx eax; cmp eax,1; sbb eax,eax; neg eax; mov [esi+0x2e0],al` (one
-// register throughout, no temporary); bar two uses edx/ecx and bar three ecx/eax, both through the byte temporary.  No new form tried.
-// OPEN (pass 3, opus): 1112/1114.  --scratch's log loses the code buffer after request ~#110 (356 requests at negative offsets),
-// so its verdict ("agrees") does not reach line 800.  By hand from the original (0x004ec16d..0x004ec17d): bar one's third arm
-// requests EDX, ECX, EDX (new round), EAX like ours, so by the round the movsx is ECX; the original's EAX means one request
-// more (or a candidate {EAX}: an inline's parameter) between the call and the movsx, with no code of its own.  Not retried.
-// OPEN (pass 4, opus): 1112/1114.  The repaired `--scratch` reaches it: #168, round {ECX} after the third arm's call, the
-// original EAX ("a candidate"), as pass 3 read by hand.  Tried: `stat->setEnabled( !oversize )` (988/1111, frame +), `oversize
-// == false` (1110), `oversize ? false : true` (1001/1109), the four statements on their own lines and braces round the third
-// arm (the same code).
-// OPEN (pass 5, opus): 1112/1114, unchanged.  `--scratch` #168 again; by the round rule the original's EAX follows if #167
-// (`mov eax,esi`, the third arm's call object) is a candidate rather than a request, so the third arm's object may be named
-// or reached through an inline there (setStatBarValueImmediate is out of line).  Tried: one `bool enabled = !oversize;`
-// after showStats for the three bars (`m_enabled = enabled` 985/1109, `setEnabled( enabled )` 986/1110, all three bars
-// 956..962); `--probe-accessor` (m_enabled through a setter 988/1111); the shapes climb (readlocal .. earlyret, beam 3: 18
-// variants, none rises).
-// OPEN (pass 6, opus): scratch, not order: no instruction moves (the movsx's register only); rules 1 and 2 do not reach it.
-// Nothing new run.
 //@WRITTEN 0x004ebc60 SimGui::GuiCompList::setSelected
 void GuiCompList::setSelected( Int32 index )
 {
    Parent::setSelected( index );
    // The previous selection's record, read when no cell is selected (in memory at +0x4/+0x8/+0xc).
    bool oldIsComponent = false;
    SSComponent *oldComponent = 0;
    SSWeaponTypeDefinition *oldWeapon = 0;
    if( selected < 0 )
    {
       switch( m_slotIndex )
       {
          case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 7:
             oldIsComponent = true;
             {
                MountPoint *slot = static_cast<Vehicle *>( m_notifiedObject )->mountSlotAt( m_slotIndex );
                oldComponent = findRegistryEntryByKey( slot->code );
             }
             break;
          case 8: case 9: case 10: case 11: case 12: case 13:
             oldIsComponent = false;
             {
                WeaponArray *weapons = static_cast<Vehicle *>( m_notifiedObject )->weaponArray;
                Weapon *mounted = weapons->mountedItem( m_slotIndex - 8 );
                oldWeapon = mounted->typeDefinition;
             }
             break;
          case 14:
             Parent::setSelected( 0 );
             break;
       }
    }
    bool oversize = false;
    if( selected != -1 )
       oversize = m_components[ selected ]->oversize;
    Control *content = root->getContentControl();
    BitmapCtrl *preview = dynamic_cast<BitmapCtrl *>( content->findControlWithTag( IDVCZ_COMP_DISPLAY ) );
    if( preview )
    {
       if( selected != -1 )
       {
          if( oversize )
          {
             if( bool( m_components[ selected ]->largeIconB ) )
                preview->setBitmap( m_components[ selected ]->largeIconB );
          }
          else
          {
             if( bool( m_components[ selected ]->largeIcon ) )
             {
                preview->setBitmap( m_components[ selected ]->largeIcon );
                preview->setTransparent( m_slotIndex != 14 );
             }
          }
       }
       else
       {
          if( oldIsComponent )
          {
             if( oldComponent->largeIconA && *oldComponent->largeIconA )
                preview->setBitmap( SimResource::loadByName( manager, oldComponent->largeIconA, true ) );
          }
          else
          {
             if( oldWeapon->largeBmp && *oldWeapon->largeBmp )
                preview->setBitmap( SimResource::loadByName( manager, oldWeapon->largeBmp, true ) );
          }
          preview->setTransparent( true );
       }
    }
    ActiveCtrl *accept = dynamic_cast<ActiveCtrl *>( content->findControlWithTag( IDVCZ_COMP_INSTALL ) );
    if( preview )
       accept->active = !oversize;
    TextWrap *name = dynamic_cast<TextWrap *>( content->findControlWithTag( IDVCZ_COMP_TD_NAME ) );
    if( selected != -1 )
    {
       const char *label = m_components[ selected ]->secondLabel;
       if( name )
       {
          name->setText( label ? label : SimTagDictionary::getString( manager, IDSTR_DEFAULT ) );
          name->enable( !oversize );
       }
... (222 more lines: git diff -W ff3639c40 ba02e16d1 -- src/game/code/ssGuiCompList.cpp)
```

## 44. `SimGui::GuiMisBriefController::buildObjectiveControls` 0x004ff550 (src/engine/SimGui/code/ssGuiMisBriefController.cpp, 2024 bytes, was DIFF)

2026-12-08 12:33, merge ba02e16d1.
- buildObjectiveControls: set() for the button, one i for the objective loops

```diff
@@ -105,218 +105,203 @@ void GuiMisBriefController::onWake()
 // Puts the current mission's campaign, name, planet, location and date, and its long description, into the briefing page.
 //@WRITTEN 0x004ff128 SimGui::GuiMisBriefController::loadMissionFields
 void GuiMisBriefController::loadMissionFields()
 {
    char date[32];
 
    if( gSsCurrentMissionBrief )
    {
       GuiTextFormat *description = dynamic_cast<GuiTextFormat *>( findControlWithTag( IDSPB_BRIEFING_VIEW ) );
       if( description )
       {
          description->setFont( 0, IDFNT_LUCIDA_9_3 );
          description->setFont( 1, IDFNT_LUCIDA_9_5 );
          description->formatControlString( gSsCurrentMissionBrief->longDescRichText, description->extent.x );
          description->extent.y = description->getHeight();
          description->resize( description->position, description->extent );
       }
       SimpleText *field = dynamic_cast<SimpleText *>( findControlWithTag( IDSPB_CAMPAIGN ) );
       if( field )
          field->setText( gSsCurrentMissionBrief->campaign );
       field = dynamic_cast<SimpleText *>( findControlWithTag( IDSPB_MISSION ) );
       if( field )
          field->setText( gSsCurrentMissionBrief->title );
       field = dynamic_cast<SimpleText *>( findControlWithTag( IDSPB_PLANET ) );
       if( field )
       {
          if( gSsCurrentMissionBrief->planet )
          {
             // The earthlike planets are all shown as Earth; the others under their own name, Venus for any other.
             bool earth = false;
             if( stricmp( gSsCurrentMissionBrief->planet, SimTagDictionary::getString( IDSTR_PLANET_ICE ) ) == 0 )
                earth = true;
             if( stricmp( gSsCurrentMissionBrief->planet, SimTagDictionary::getString( IDSTR_PLANET_DESERT ) ) == 0 )
                earth = true;
             if( stricmp( gSsCurrentMissionBrief->planet, SimTagDictionary::getString( IDSTR_PLANET_TEMPERATE ) ) == 0 )
                earth = true;
             if( earth )
                field->setText( SimTagDictionary::getString( IDSTR_PLANET_EARTH ) );
             else if( stricmp( gSsCurrentMissionBrief->planet, SimTagDictionary::getString( IDSTR_PLANET_MARS ) ) == 0 )
                field->setText( SimTagDictionary::getString( IDSTR_ADN_PLANET_MARS ) );
             else if( stricmp( gSsCurrentMissionBrief->planet, SimTagDictionary::getString( IDSTR_PLANET_EUROPA ) ) == 0 )
                field->setText( SimTagDictionary::getString( IDSTR_ADN_PLANET_EUROPA ) );
             else if( stricmp( gSsCurrentMissionBrief->planet, SimTagDictionary::getString( IDSTR_PLANET_MERCURY ) ) == 0 )
                field->setText( SimTagDictionary::getString( IDSTR_ADN_PLANET_MERCURY ) );
             else if( stricmp( gSsCurrentMissionBrief->planet, SimTagDictionary::getString( IDSTR_PLANET_MOON ) ) == 0 )
                field->setText( SimTagDictionary::getString( IDSTR_ADN_PLANET_MOON ) );
             else if( stricmp( gSsCurrentMissionBrief->planet, SimTagDictionary::getString( IDSTR_PLANET_PLUTO ) ) == 0 )
                field->setText( SimTagDictionary::getString( IDSTR_ADN_PLANET_PLUTO ) );
             else if( stricmp( gSsCurrentMissionBrief->planet, SimTagDictionary::getString( IDSTR_PLANET_TITAN ) ) == 0 )
                field->setText( SimTagDictionary::getString( IDSTR_ADN_PLANET_TITAN ) );
             else
                field->setText( SimTagDictionary::getString( IDSTR_ADN_PLANET_VENUS ) );
          }
          else
             field->setText( "" );
       }
       field = dynamic_cast<SimpleText *>( findControlWithTag( IDSPB_LOCATION ) );
       if( field )
          field->setText( gSsCurrentMissionBrief->location );
       field = dynamic_cast<SimpleText *>( findControlWithTag( IDSPB_DATE ) );
       if( field )
       {
          ssFormatCampaignDate( gCampaignRoster.campaign->curDate, date );
          field->setText( date );
       }
    }
 }
 
 // Builds the objectives page: a heading and one GuiTextWrap per active primary objective, the same for the secondary ones, and, when the
 // mission has more than one drop point, a panel of drop point buttons with their descriptions.  `$Gui::NoAutoCreate` skips all of it.
-// OPEN: 556 of 557; the original stores buttonPosition.x = 10 after loading y and `lea edx,&buttonPosition`, ours before; tried:
-// --permute of the four Point2I stores (pos.y first moves the store later still), set(), the Point2I constructor and temporaries
-// in resize's arguments (copies: +8 bytes), `GAP + y`, `y; += GAP`, separate and swapped declarations.
-// OPEN (pass 2, opus): the original (0x004ffb21..0x004ffb48) loads y and takes &buttonPosition before storing x = 10, then adds 5
-// and stores y; no by-value copy, so no set()/ctor.  Tried: set() on either or both (+2/+8 bytes), `Int32 buttonY = y + GAP;`
-// before the stores (same as set), `buttonPosition.y = y; .x = X; .y += GAP;` (555), operator()( x, y ) in place and inside
-// resize's arguments (555, 2032 bytes), --shapes --climb --beam 3 (55 variants, none better).
-// OPEN (pass 3, opus): 556/557, the scheduler's place for an integer immediate store (no register request), so not a
-// scratch-register difference; not retried.
-// OPEN (scheduler, 2026-12-02): an emission order: y is loaded before `x = 10` is stored; tried `Int32 buttonY` (525) and
-// a `const Point2I &` for resize (526).
-// OPEN (pass 4, opus): order: 0x004ffb21..: emission (a frame read cannot pass an earlier frame write, so the y load before the
-// `x = 10` store is the emitted order).  Rule 1 does not reach it (the two leas are resize's arguments, scheduled up); no
-// declaring block inside the window.  Tried: `Int32 top = y;` before the stores (525), `Point2I buttonPosition( X, y + GAP )`
-// after the extent stores (523/555, 2032 B), `GAP + y` (the same).
 //@WRITTEN 0x004ff550 SimGui::GuiMisBriefController::buildObjectiveControls
 void GuiMisBriefController::buildObjectiveControls()
 {
    if( !Console->getBoolVariable( "Gui::NoAutoCreate", false ) )
    {
       Control *pane = findControlWithTag( IDSPB_OBJ_LIST_SC_PANE );
       Control *list = findControlWithTag( IDSPB_OBJ_ACTIVE_ARRAY );
+      Int32 i;
       {
          bool first = true;
-         for( Int32 i = 0; i < gSsPrimaryObjectives.size(); i++ )
+         for( i = 0; i < gSsPrimaryObjectives.size(); i++ )
          {
             if( SimTagDictionary::getString( IDSTR_OBJ_ACTIVE ) == gSsPrimaryObjectives[ i ]->status )
             {
                if( first )
                {
                   SimpleText *heading = new SimpleText;
                   manager->addObject( heading );
                   heading->setFont( IDFNT_LUCIDA_9_3 );
                   heading->setText( SimTagDictionary::getString( IDSTR_LIST_PRIMARY_OBJS ) );
                   heading->position.x = 0;
                   heading->extent.x = list->extent.x - MIS_BRIEF_TEXT_WIDTH_INSET;
                   heading->extent.y = MIS_BRIEF_HEADING_HEIGHT;
                   list->addObject( heading );
                   first = false;
                }
                GuiTextWrap *text = new GuiTextWrap;
                manager->addObject( text );
                text->textVPosDelta = MIS_BRIEF_OBJECTIVE_V_DELTA;
                text->position.x = MIS_BRIEF_OBJECTIVE_X;
                text->extent.x = list->extent.x - MIS_BRIEF_TEXT_WIDTH_INSET;
                text->m_entryKey = i + 1;
                text->message = IDSPB_OBJ_ACTIVE_ARRAY;
... (103 more lines: git diff -W ff3639c40 ba02e16d1 -- src/engine/SimGui/code/ssGuiMisBriefController.cpp)
```

## 45. `SimGui::HudMtrAimReticle::renderAiDebugOverlay` 0x0051ed68 (src/engine/SimGui/code/ssHudMtrAimReticle.cpp, 2520 bytes, was DIFF)

2026-12-08 12:33, merge ba02e16d1.
- renderAiDebugOverlay: at.set() and one size local for both arms: MATCH
- HudMtrAimReticle::renderAiDebugOverlay: OPEN note, set() and the cut proven

```diff
@@ -680,132 +680,119 @@ static inline bool showsNameTags( Vehicle *vehicle )
 //@WRITTEN 0x0051ed68 SimGui::HudMtrAimReticle::renderAiDebugOverlay
 void HudMtrAimReticle::renderAiDebugOverlay( GFXSurface *surface, TS::Camera *camera )
 {
    Vector<SSSensorBlip> &contacts = m_watchedVehicle->sensorRecord.contacts;   // 0x0051ed74..0x0051ed83
    if( !showsNameTags( m_watchedVehicle ) )                                   // 0x0051ed8a..0x0051edbb
       return;
    UInt8 mode = HUD_AI_MODE_MARKER | HUD_AI_MODE_LABEL;                       // 0x0051edc1
    Point3F cameraAt = camera->getTCW().p;                                     // 0x0051edc6..0x0051edf5
    Point3F forward;
    camera->getTCW().getRow( HUD_INDICATOR_FORWARD_ROW, &forward );             // 0x0051edfc..0x0051ee23
    Point2I at;
    const char *label;
    Int32 cell = m_resourceSets[ m_canvasMeetsMinimumResolution ].font->getHeight();   // 0x0051ee2a..0x0051ee53
    if( cell % 2 == 1 )                                                        // 0x0051ee57..0x0051ee68
       cell++;                                                                 // 0x0051ee6a
    Int32 pad = m_resourceSets[ m_canvasMeetsMinimumResolution ].font->getSpacing() * 2;   // 0x0051ee6e..0x0051ee86
    PlayerManager *players = PlayerManager::get( manager );                    // 0x0051ee8a..0x0051eecf
    if( !players )                                                             // 0x0051eed3
       return;
    Point3F middle;
    TS::TransformedVertex projected;
    Point3F ownAt = m_watchedVehicle->getTransform().p;                             // 0x0051eedf..0x0051ef10
    for( Int32 i = 0; i < contacts.size(); i++ )                               // 0x0051ef17..0x0051f721
    {
       SSSensorBlip *blip = &contacts[ i ];                                  // 0x0051ef22..0x0051ef31
       SimObject *object = manager->findObject( blip->objectId );               // 0x0051ef35..0x0051ef41
       if( !object )                                                           // 0x0051ef44
          continue;
       if( !( object->getType() & HUD_RETICLE_TYPE_VEHICLE_LIKE ) )            // 0x0051ef4c..0x0051ef5c
          continue;
       Vehicle *other = static_cast<Vehicle *>( object );    // 0x0051ef62
       Box3F box = other->getBoundingBox();
       middle.x = ( box.fMax.x + box.fMin.x ) * 0.5f;
       middle.y = ( box.fMax.y + box.fMin.y ) * 0.5f;
       middle.z = box.fMax.z;   // 0x0051efaa..0x0051efe7
       Point3F toObject = middle - cameraAt;                                   // 0x0051efee..0x0051f03a
       if( !( m_dot( forward, toObject ) > 0.0f ) )                            // 0x0051f045..0x0051f066
          continue;
       camera->transformProject( middle, &projected );                         // 0x0051f06c..0x0051f13e
       if( !( projected.fStatus & TS::TransformedVertex::Projected ) )         // 0x0051f147
          continue;
-      // OPEN: 598/600.  The original stores at.x (ebp) before at.y (eax); here at.y goes first.  ssm try: set(), the
-      // Point2I constructor (in place and assigned), a y local, a comma expression, x declared outside the loop (11
-      // forms); each other form spills y or grows the frame.  Round 75: Tribes' `Point2I ul( v.fPoint.x, v.fPoint.y )`
-      // (implicit conversions), at( x, y ), at.set( x, (Int32) y ) with the x local, --probe: none better.
-      // OPEN (pass 2, opus): both __ftol results are live together (x in EBP, y in EAX) before the two stores, x first.
-      // Tried: `at.x = fx; at.y = fy;` (588), `Int32 x = fx, y = fy; at.x = x; at.y = y;` (585), a Point2F copy (583).
-      // OPEN (pass 3, opus): 599/600, the order of the two stores after __ftol, no scratch register involved; not retried.
-      // OPEN (scheduler, 2026-12-02): an emission order: the x store emitted before the y store, both after the two __ftol.
-      // OPEN (pass 4, opus): order: 0x0051f16b: emission (two frame stores keep their emitted order; the window runs from
-      // __ftol's return to the `je`, no label).  Neither rule applies: no call takes them, no declaring block between.  Not
-      // retried beyond passes 1-3 (set, the constructor, locals).
-      Int32 x = (Int32) projected.fPoint.x;                                   // 0x0051f155..0x0051f173
-      at.y = (Int32) projected.fPoint.y;
-      at.x = x;
+      at.set( (Int32) projected.fPoint.x, (Int32) projected.fPoint.y );
       if( mode & HUD_AI_MODE_MARKER )                                         // 0x0051f177
          at.x -= cell >> 2;                                                   // 0x0051f17e..0x0051f185
       if( Console->getBoolVariable( "$Gui::DebugAI", false ) || ( m_distf( ownAt, other->getTransform().p ) <= HUD_AI_LABEL_RANGE && ( mode & HUD_AI_MODE_LABEL ) ) )   // 0x0051f189..0x0051f22d
       {
          label = other->getDisplayName( m_watchedVehicle->team );                      // 0x0051f22f..0x0051f244
          at.x -= m_resourceSets[ m_canvasMeetsMinimumResolution ].font->getStrWidth( label ) >> 1;   // 0x0051f248..0x0051f266
          if( mode & HUD_AI_MODE_MARKER )                                      // 0x0051f26a
             at.x -= pad >> 1;                                                 // 0x0051f271..0x0051f277
       }
       else
          label = 0;                                                           // 0x0051f27d
       if( mode & HUD_AI_MODE_MARKER )                                         // 0x0051f283
       {
          Int32 color;
          switch( blip->teamMask )                                               // 0x0051f28e..0x0051f29c
          {
             case 1: color = HUD_RETICLE_TEAM_FIRST;       break;              // 0x0051f2c9
             case 2: color = HUD_RETICLE_TEAM_FIRST + 1;   break;              // 0x0051f2d0
             case 4: color = HUD_RETICLE_TEAM_FIRST + 2;   break;              // 0x0051f2db
             case 8: color = HUD_RETICLE_TEAM_FIRST + 3;   break;              // 0x0051f2e5
             case 0: color = HUD_RETICLE_TEAM_NEUTRAL;     break;              // 0x0051f2ef
          }
-         Int32 half = cell >> 1;                                              // 0x0051f2f7
+         Int32 size = cell >> 1;                                              // 0x0051f2f7: half the cell, then the whole cell for the pulsing triangle
          Point3F first, second, third;
          if( blip->objectFlags & HUD_AI_BLIP_PULSING )                        // 0x0051f301
          {
-            Point2I centre( at.x + half, at.y + half );                       // 0x0051f30b..0x0051f32c
+            Point2I centre( at.x + size, at.y + size );                       // 0x0051f30b..0x0051f32c
             float full = (float) ( cell * 2 );                                // 0x0051f33b..0x0051f34f
-            Int32 radius = cell;                                              // 0x0051f356: held in eax
-            first.set( centre.x - radius, centre.y - radius, 1.0f );
-            second.set( centre.x + radius, centre.y - radius, 1.0f );
-            third.set( centre.x, centre.y + radius, 1.0f );
+            size = cell;
+            first.set( centre.x - size, centre.y - size, 1.0f );
+            second.set( centre.x + size, centre.y - size, 1.0f );
+            third.set( centre.x, centre.y + size, 1.0f );
             surface->setFillMode( GFX_FILL_CONSTANT );                        // 0x0051f468
             surface->setFillColor( color );                                   // 0x0051f485
             surface->addVertex( &first, (DWORD) 0 );                          // 0x0051f496
             surface->addVertex( &second, (DWORD) 0 );                         // 0x0051f4a7
             surface->addVertex( &third, (DWORD) 0 );                          // 0x0051f4b8
             surface->emitPoly();                                              // 0x0051f4c0
             surface->setConstantAlpha( 1.0f );                                // 0x0051f4c3..0x0051f4cd
             drawPulsingContactTriangle( surface, blip, m_canvasMeetsMinimumResolution, centre, (float) ( cell >> 1 ), manager->getCurrentTime() );   // 0x0051f4d0..0x0051f517
             surface->setConstantAlpha( HUD_RETICLE_BITMAP_ALPHA );            // 0x0051f51c..0x0051f526
          }
          else
          {
             first.set( (float) at.x, (float) at.y, 1.0f );                // 0x0051f52e..0x0051f572
             second.set( (float) ( at.x + cell ), (float) at.y, 1.0f );    // 0x0051f57d..0x0051f5bf
-            third.set( (float) ( at.x + half ), (float) ( at.y + cell ), 1.0f );   // 0x0051f5ca..0x0051f61e
+            third.set( (float) ( at.x + size ), (float) ( at.y + cell ), 1.0f );   // 0x0051f5ca..0x0051f61e
             surface->setFillMode( GFX_FILL_CONSTANT );                        // 0x0051f62c
             surface->setFillColor( color );                                   // 0x0051f649
             surface->addVertex( &first, (DWORD) 0 );                          // 0x0051f65a
             surface->addVertex( &second, (DWORD) 0 );                         // 0x0051f66b
             surface->addVertex( &third, (DWORD) 0 );                          // 0x0051f67c
             surface->emitPoly();                                              // 0x0051f684
          }
          at.x += cell;                                                        // 0x0051f687
       }
... (21 more lines: git diff -W ff3639c40 ba02e16d1 -- src/engine/SimGui/code/ssHudMtrAimReticle.cpp)
```

## 46. `SimGui::DebriefDelegate::resolveVehicleDefsForLoadout` 0x00544f74 (src/game/code/ssDebriefDelegate.cpp, 1794 bytes, was DIFF)

2026-12-08 12:33, merge ba02e16d1.
- resolveVehicleDefsForLoadout: one snapshot pointer, named array, MATCH
- resolveVehicleDefsForLoadout: OPEN note, three forms and the cut proven

```diff
@@ -123,235 +123,218 @@ void DebriefDelegate::onRemove()
 // The screen's three buttons.  Leaving clears both campaign copies and goes to the main menu.  Accepting the result advances the
 // campaign to the next mission the briefing named (its date, cinematic and scramble flag included) and plays the cinematic that
 // precedes it.  Retrying restores the campaign from the copy made before the mission.
 //@WRITTEN 0x00544e3c SimGui::DebriefDelegate::onMessage
 DWORD DebriefDelegate::onMessage( SimObject *sender, DWORD msg )
 {
    switch( msg )
    {
       case MsgToMainMenu:
          ssFlushMissionBrief();
          resolveCurrentMissionPath( manager );
          gCampaignRoster.clear();
          gCampaignScreenRoster.clear();
          m_canvas->onMessage( this, CAMPAIGN_MSG_NO_MISSION );
          return 0;
       case MsgContinue:
          gCampaignRoster.dirty = 1;
          gCampaignRoster.campaign->unidentifiedTailWord = gCampaignRoster.campaign->curDate;
          gCampaignRoster.campaign->curDate = gSsCurrentMissionBrief->dateOnMissionEnd;
          gCampaignRoster.campaign->curMission = gSsCurrentMissionBrief->nextMission;
          gCampaignRoster.campaign->unidentifiedFlag30 = gSsCurrentMissionBrief->scrambleNextMission;
          gCampaignRoster.campaign->cinematicRec = gSsCurrentMissionBrief->endCinematicRec;
          gCampaignRoster.campaign->cinematicSmk = gSsCurrentMissionBrief->endCinematicSmk;
          ssFlushMissionBrief();
          resolveCurrentMissionPath( manager );
          gCampaignScreenRoster.clear();
          ssExportMissionVariables( &gCampaignRoster );
          ssCompactCampaignSquadSlots( &gCampaignRoster );
          playPreDebriefCinematic( manager, m_canvas );
          return 0;
       case MsgRetry:
          ssFlushMissionBrief();
          resolveCurrentMissionPath( manager );
          gCampaignRoster.clear();
          gCampaignRoster.copyFrom( &gCampaignScreenRoster );
          gCampaignRoster.installLoadedCampaign();
          gCampaignScreenRoster.clear();
          playPreDebriefCinematic( manager, m_canvas );
          return 0;
    }
    return Parent::onMessage( sender, msg );
 }
 
 // Works out what the debriefing's inventory columns hold.  A campaign that keeps a per-planet inventory has the five records cleared;
 // the stock is the campaign's inventory plus its alternate one; for every component, weapon and chassis whose tech level the campaign
 // has reached, what the planet gained during the mission is told apart by whether the squad already owned the kind.  Then the
 // squad's new vehicles are loaded beside the old ones and every chassis, component and weapon that is new on them is taken out of
 // the planet's (or else the stash's) count and added to the squad's taken record; a pilot who has joined is flagged.
-// OPEN (pass 2, opus): 516/525 (layout 516), the original's 1794 bytes: sweep d kept, `if( ( component = findRegistryEntryByKey( .. ) ) != 0 && ( !before || .. ) )` in the mount loop.  Left: the original tests ebp (the stored component) where ours tests eax, and the two weapon-list copies' registers (below).
-// OPEN (pass 3, opus): the mount loop's original is `mov ebp,eax; test ebp,ebp` (the stored component tested); tried: `SSComponent
-// *component = find( .. ); if( component && ( .. ) )` and as two `continue`s (508, 1785 B); `int`/`UInt32` type, `j + 1`, `!= 0`
-// spellings (no change); one `definition` and/or one `pilot` for both loops (frame only, 516 layout); `ssm alloc --solve`: no
-// single change gives the original (closest: component must outrank @temp3 by 2.00).
-// OPEN: 508/525.  A `(void) type;` after `Int32 type = weapons.bytes[ 1 + j ];` gives 519 and the shipped size (the mount loop's walker in ebx, component in ebp): the original uses `type` once more there; not kept, the function does not match with it.  Ruled out for that use: `type && (...)` nested, `type != 0`, `continue` on zero, no local (the byte re-read), type declared outside the loop; before and after both work.  Left: the two weapon-list
-// copies load the WeaponArray pointer into eax (and set ecx = 3 first in the second); ours use edx / ecx.  Tried: assignment against
-// initialisation and copy-construction for both lists, a const Vehicle cast, getTypeList() / getWeaponArray() inline getters (not
-// kept), component declared once at the top, mount/component hoisted, mount bound inlined.
-// OPEN (pass 4, opus): 516/525.  --scratch: #178 (the mount loop's `before` load: ours EDX, the original EAX), #193 and #198
-// (the WeaponArray pointer for each typeList copy: ours EDX/ECX, the original EAX): "requested as {EAX}: a candidate".  Tried
-// (--combine): `SSComponent *component = find( .. ); if( component && .. )` (508, 1785 B), `WeaponArray *array =
-// vehicle->weaponArray;` before the copy (514, 1802 B: the pointer goes to a slot), the same for before's copy in a block
-// (519 layout, 459 exact, 1802 B), all three together (509).  Left: the candidate without a frame slot (an inline's result).
-// OPEN (pass 5, opus): 516/525, unchanged.  The declared `SSComponent *component = find( .. ); if( component && .. )` gives the
-// original's `mov; test ebp`-shape test but swaps ebx/ebp (component EBX, the mountCodes walker EBP: 480/508, 1785 B).
-// Tried (--combine): with `Int32 key = component->key;` for the five quota indexes (215..236), with the mount bound
-// `definition->mountPointDefinitions.size()` in the loop test (426..434), `before == 0 || find( .. ) == 0` (the same code).
-// The shapes climb (readlocal .. earlyret, beam 3: 34 variants) finds nothing.  Left as pass 4 says.
-// OPEN (1.004, opus): 1.004 0x005474a8: the same code (offsets only): no evidence.
-// OPEN (pass 6, opus): scratch, not order: the `mov ecx,0x3` moved in the second copy follows from the WeaponArray pointer's
-// register (EAX in the original, which the scheduler then pairs differently); rules 1 and 2 do not reach it.  Nothing new run.
 //@WRITTEN 0x00544f74 SimGui::DebriefDelegate::resolveVehicleDefsForLoadout
 void DebriefDelegate::resolveVehicleDefsForLoadout()
 {
    if( !gCampaignRoster.campaign->usePlanetInv )
       return;
 
    ssClearVehicleQuotaRecord( &m_recoveredPilots );
    ssClearVehicleQuotaRecord( &m_squadTaken );
    ssClearVehicleQuotaRecord( &m_gainedNewType );
    ssClearVehicleQuotaRecord( &m_gainedKnownType );
    ssClearVehicleQuotaRecord( &m_stockTotal );
 
    SaveGame::Inventory *planet = gCampaignRoster.campaign->findPlanetByName( gSsCurrentMissionBrief->planet );
    SaveGame::Inventory *stash = &gCampaignRoster.stashVehicleQuota;
    SaveGame::Inventory *oldStash = &gCampaignScreenRoster.stashVehicleQuota;
    SaveGame::Inventory *oldPlanet = gCampaignScreenRoster.campaign->findPlanetByName( gSsCurrentMissionBrief->planet );
    SaveGame::Inventory *inventory = &gCampaignRoster.campaign->inventory;
    SaveGame::Inventory *alternate = &gCampaignRoster.campaign->alternateInventory;
 
    for( Int32 i = 0; i < DEBRIEF_COMPONENT_COUNT; i++ )
    {
       m_stockTotal.m_componentQuota[ i ] = inventory->m_componentQuota[ i ] + alternate->m_componentQuota[ i ];
       SSComponent *component = findRegistryEntryByKey( i );
       if( component && component->maxAgg <= gCampaignRoster.campaign->techLevel )
       {
          Int32 gain = planet->m_componentQuota[ i ] - inventory->m_componentQuota[ i ] - oldPlanet->m_componentQuota[ i ];
          if( gain > 0 )
          {
             if( oldPlanet->m_componentQuota[ i ] > 0 || oldStash->m_componentQuota[ i ] > 0 )
                m_gainedKnownType.m_componentQuota[ i ] = gain;
             else
                m_gainedNewType.m_componentQuota[ i ] = gain;
          }
          gain = stash->m_componentQuota[ i ] - alternate->m_componentQuota[ i ] - oldStash->m_componentQuota[ i ];
          if( gain > 0 )
          {
             if( oldPlanet->m_componentQuota[ i ] > 0 || oldStash->m_componentQuota[ i ] > 0 )
                m_gainedKnownType.m_componentQuota[ i ] += gain;
             else
                m_gainedNewType.m_componentQuota[ i ] += gain;
          }
       }
    }
    for( Int32 w = 0; w < DEBRIEF_WEAPON_COUNT; w++ )
    {
       m_stockTotal.m_weaponQuota[ w ] = inventory->m_weaponQuota[ w ] + alternate->m_weaponQuota[ w ];
       SSWeaponTypeDefinition *weapon = ssTickFindGlobalTypeById( w );
       if( weapon && weapon->techLevel <= gCampaignRoster.campaign->techLevel )
       {
... (132 more lines: git diff -W ff3639c40 ba02e16d1 -- src/game/code/ssDebriefDelegate.cpp)
```

## 47. `ChatPlugin::consoleCallback` 0x00550a10 (src/game/code/ssChatPlugin.cpp, 2888 bytes, was DIFF)

2026-12-03 05:04, merge 5a0f94cbc.
- ChatPlugin::consoleCallback: MATCH, else-delete forms and Say's break test

```diff
@@ -32,338 +32,308 @@ inline void ChatPlugin::postEventTo( SimEvent *event, int target )
 //@WRITTEN 0x005509a4 ChatPlugin::init
 void ChatPlugin::init()
 {
    console->addCommand( Say, "say", this, 0 );
    console->addCommand( Say3D, "say3D", this, 0 );
    console->addCommand( SetChannel, "setChannel", this, 0 );
    console->addCommand( KillChannel, "killChannel", this, 0 );
    console->addCommand( FlushChannel, "flushChannel", this, 0 );
 }
 
-// OPEN: 697 of 1349 (774 layout-blind). esi/edi hold this/argc swapped: `(void) manager;` at the end gives 768/831 and makes arms 1 and 2
-// OPEN: match apart from layout, so the original mentions manager once more than we do (natural use not found; not committed). Then arm 3
-// OPEN: (killChannel) keeps atoi's argument copy on the stack where ours uses edi; a function-scope `Int32 channel` (original keeps it in
-// OPEN: memory) gives 838 layout-blind with the (void). ssm try --probe, --alt on the atoi line run.
-// OPEN (pass 2, opus): 699/862, 774 layout, unchanged.  The file-local ssFindPlayerManager is gone for the engine's PlayerManager::get( manager )
-// (the same bytes at both sites).  Not reached: which statement carries the original's extra use of manager.
-// OPEN (pass 3, opus): 773/862 (819): sweep d kept, killChannel as `if( key > MAX ) delete event; else { .. }` and flushChannel's server test as `!= manager` with the scheduler arm first; the same `!=` at configureChannel or killChannel loses 3.  Left: --class "the same callees in another order", an `add`/`fmul` only the original has.
-// OPEN (pass 4, opus): 773/862 (819).  `alloc --scratch` #230 (killChannel's postEventTo second zero ECX against EDX, one
-// request more in the original): the original homes postEventTo's event and &event->address there (`mov [ebp+S],ebx; mov
-// eax,[ebp+S]; add eax,0x10; mov [ebp+S],eax`, a fresh `xor edx,edx` per zero) as it does in configureChannel; ours homes
-// only the event.  The killChannel test as `<= MAX` with the delete in the else: 698/771.  The cut, not a shape found here.
-// OPEN (pass 5, opus): 773/862 (819).  `--frame`: ours has four records more before flushChannel's Scheduler post (line 333):
-// killChannel's Dispatcher postEventTo `<temp>` (#36 of 84), and flushChannel's `channel`, atoi `<temp>` and `new` `<temp>`
-// (#53, #54, #37), all BELOW THE CUT, none in the original's frame (it keeps them in registers: fewer candidates above).
-// Tried singly: flushChannel without `channel` (`event->eventKey = atoi( argv[1] );` after the new, either store first:
-// 745/780), the same in killChannel (714/790), flushChannel's test as `== manager` with the Dispatcher arm first (774/786),
-// killChannel's `<= MAX` (698/771), both (699/774).  Left: which of the 84 entries the original does not have.
-// OPEN (pass 6, opus): 773/862 (819).  Both arms without `channel` together (`event->eventKey = atoi( argv[1] );`):
-// 709/762.  Not reached: the other arms' locals one at a time as the cut's extra entries.
-// OPEN (1.004, opus): 1.004 0x00553834 adds a return of a string after the Target and TargetTeam blocks (no tracked target); every frame offset is the target's, and the block after each new return takes EDX where the target has ECX (the return's mov eax restarts the round): manager's and channel's allocation unchanged, no evidence on the missing entry.
-// OPEN (pass 7, opus): cut.  killChannel's code order in the original is `if( key <= MAX ) { posts } else delete event;` (the
-// posts follow `ja`, the delete is last), which halves the posts' weights: that is why the original homes postEventTo's event
-// and address there.  With that form (698/771) `this` falls to 3.086 under argc's 3.199 (ESI/EDI swap); the table rewrite
-// `this` above argc gives 768/862: left then are killChannel's `channel` and atoi argument copy (c55/c56, 0.336, homed in the
-// original, EDI in ours), flushChannel's `new` <temp> (EBX in the original, homed in ours) and flushChannel's branch sense.  So
-// the original has `this` heavier than argc AND more entries at >= 0.336 before c55; neither found.  Kept the `> MAX` form
-// (773/819) until they are.
-// OPEN (pass 8, opus): 773/862 (819).  `--table` with the `<=` form: argc 3.20 = 9 mentions x 0.25 (the outer switch
-// counts as 4 arms) + 11 x 0.13 (Say3D's then-arm, Say's ifs) + 1 x 0.07; this 3.09 = 1 + 3 x 0.13 + small ones.  One argc
-// mention at 0.13 fewer, or one `this`/`manager` mention more at 0.13, puts this above argc.  Tried (with `<=`): Say's
-// post as `if( messageName && strlen( messageName ) > MAX ) break; ssPostChatMessage( .. );` (the same output as `<=`
-// alone, 698/771); the shapes climb on the `<=` body (650 variants) returns to the committed `>` form.
 //@WRITTEN 0x00550a10 ChatPlugin::consoleCallback
 const char *ChatPlugin::consoleCallback( CMDConsole *con, int id,
                                         int argc, const char *argv[] )
 {
    if( manager->getId() == 0 )
       return "false";
 
    switch( id )
    {
       case Say:
       {
          if( argc < 2 )
             break;
          --argc;
          ++argv;
          Int32 recipient = atoi( *argv );
          Int32 channel;
          const char *messageName = 0;
          const char *text = 0;
          switch( recipient )
          {
             case 0:
             {
                if( !stricmp( *argv, "Target" ) )
                {
                   Vehicle *vehicle = ssFindLocalPlayerVehicle( manager );
                   if( vehicle && vehicle->trackedTarget )
                   {
                      Vehicle *target;
                      SimObject *tracked = vehicle->trackedTarget;
                      target = dynamic_cast<Vehicle *>( tracked );
                      if( target )
                         recipient = target->ownerClientId;
                      break;
                   }
                }
                else if( !stricmp( *argv, "TargetTeam" ) )
                {
                   Vehicle *vehicle = ssFindLocalPlayerVehicle( manager );
                   if( vehicle && vehicle->trackedTarget )
                   {
                      Vehicle *target;
                      SimObject *tracked = vehicle->trackedTarget;
                      target = dynamic_cast<Vehicle *>( tracked );
                      if( target )
                         recipient = target->team;
                      break;
                   }
                }
                else if( !stricmp( *argv, "MyTeam" ) )
                {
                   Vehicle *vehicle = ssFindLocalPlayerVehicle( manager );
                   if( vehicle )
                      recipient = vehicle->team;
                   break;
                }
                else if( recipient == 0 || !stricmp( *argv, "Everybody" ) )
                {
                   recipient = 0;
                   break;
                }
                // anything else falls into the neutral case
             }
             case IDSTR_TEAM_NEUTRAL: recipient = 0; break;
             case IDSTR_TEAM_YELLOW: recipient = 1; break;
             case IDSTR_TEAM_RED: recipient = 4; break;
             case IDSTR_TEAM_BLUE: recipient = 2; break;
             case IDSTR_TEAM_PURPLE: recipient = 8; break;
             default:
             {
                PlayerManager *players = PlayerManager::get( manager );
                if( !players )
                   return "false";
                Vector<PlayerRep *>::iterator entry = players->playerReps.begin();
                for( ; entry != players->playerReps.end(); ++entry )
                {
                   if( (*entry)->id == recipient )
... (230 more lines: git diff -W 42a612269 5a0f94cbc -- src/game/code/ssChatPlugin.cpp)
```

## 48. `VehicleRenderImage::updateGroundMaterial` 0x0048441c (src/game/code/ssVehicleRenderImage.cpp, 824 bytes, was DIFF)

2026-12-03 04:38, merge 42a612269.
- updateGroundMaterial: MATCH, the interior arm's list indexed with operator[]
- updateGroundMaterial: one materialIndex for both arms (214/217, 824 B)

```diff
@@ -278,194 +278,175 @@ void VehicleRenderImage::clearMaterialOverrideActive()
 //=============================================================================================
 //
 //   0x00484174   sampleGroundLightLevel   622 bytes
 //
 //=============================================================================================
 //
 // It transforms the shape center to world space, lifts the near endpoint by the shape radius,
 // casts a 100-unit ray downward through the supplied SimContainer, and writes a sampled ground
 // light level through `out`. GridFile::getMaterial (0x005f01b8) is only the gate; the packed word
 // comes from GridFile::getLighting (0x005f0304). `SimCollisionInfo` and `SimContainerQuery` are the
 // engine types: 0x00592ba8 constructs the former, whose shipped class record is 0x98 bytes; its
 // shipped destructor at 0x004ab16c tears down only the CollisionSurfaceList at +0x10. The query's
 // detail dword at +0x0c is deliberately left unwritten, as in the original.
 //
 // THE POOL CARRIES A THIRD FLOAT WIDTH.  0x00484322, 0x00484341 and 0x0048435b are `fld TBYTE`
 // (db 2d) -- 80-bit x87 long doubles, padded to a 12-byte stride -- while 0x00484234 and the four
 // luminance loads are `fld DWORD` (d9 05).  Dumped as floats the three tbytes print as -8.2e-34
 // over and over.  They are 16/15 scaled by 2^-12, 2^-8 and 2^-4, i.e. 1/0xf00, 1/0xf0 and 1/0xf:
 // the reciprocals that normalise the three nibbles of a 4-4-4 packed colour word.
 //
 // THE LUMINANCE PAIRING IS THE SHIPPED ONE AND IT IS NOT THE TEXTBOOK ONE.  0.299 multiplies the
 // HIGH nibble, 0.587 the LOW nibble and 0.114 the MIDDLE one. Either the packed word is R:B:G
 // high-to-low, or the shipped code has G and B transposed.
 //
 // THE STORE AND RELOAD AT 0x004843a9/0x004843ab IS LOAD-BEARING.  The sum is rounded to single
 // precision on the way out and reloaded before the 2.0f multiply, so it is TWO statements and not
 // one expression: at x87 extended precision they differ.
 //
 //@WRITTEN 0x00484174 ssSampleGroundLightLevel
 bool ssSampleGroundLightLevel( float *out, const TMat3F *transform,
                                TS::ShapeInstance *shapeInstance, SimContainer *container )
 {
    // The early exits precede the shipped SimCollisionInfo construction.
    if( !container || !shapeInstance )
       return false;                                            // 0x00484186..0x00484191
 
    SimCollisionInfo collisionInfo;                            // 0x0048419e
    SimContainerQuery query;
    Point3F worldProbePoint;
    UInt16 lightWord;
    bool haveLight;
 
    query.id = -1;                                              // 0x004841a3
    query.type = -1;                                            // 0x004841ad
    query.mask = SimTerrainObjectType | StaticInterior::ObjectType; // 0x004841b7
 
    // The shipped read at instance+0x70 is ShapeInstance::fpShape. Its center and radius
    // are the point at Shape+0x08 and the lift at Shape+0x04 respectively.
    m_mul( shapeInstance->getShape().fCenter, *transform, &worldProbePoint );       // 0x004841c1..0x004841d2
 
    query.box.fMin = worldProbePoint;                           // 0x004841da
    query.box.fMin.z += shapeInstance->getShape().fRadius;      // 0x004841fe
 
    query.box.fMax = worldProbePoint;                           // 0x00484210
    query.box.fMax.z -= SS_AI_PROBE_DEPTH;                      // 0x00484234
 
    if( container->findLOS( query, &collisionInfo, SimCollisionImageQuery::Normal ) )   // 0x00484246..0x00484259
    {
 
       haveLight = false;                                          // 0x0048426d
       if( collisionInfo.object->getType() & SimTerrainObjectType )  // 0x00484274
       {
          SimTerrain *terrain = (SimTerrain *) collisionInfo.object;
          if( terrain->getGridFile()->getMaterial( *(Point2F *) &collisionInfo.surfaces[ 0 ].position ) )   // 0x004842a0
          {
             terrain->getGridFile()->getLighting( *(Point2F *) &collisionInfo.surfaces[ 0 ].position, lightWord );  // 0x004842ca
             haveLight = true;                                  // 0x004842cf
          }
       }
       else if( collisionInfo.object->getType() & StaticInterior::ObjectType )
       {
          *out = SS_AI_ONE;                                     // 0x004842e6
          return true;                                          // 0x004842ec
       }
 
       if( haveLight )                                          // 0x00484302
       {
          // 0x0048430a.  The three nibbles go through the by-value constructor arguments.
          Point3F colour( (float) ( SS_AI_NIBBLE_HI_SCALE * ( lightWord & 0x0f00 ) ),
                          (float) ( SS_AI_NIBBLE_MID_SCALE * ( lightWord & 0x00f0 ) ),
                          (float) ( SS_AI_NIBBLE_LO_SCALE * ( lightWord & 0x000f ) ) );
 
          // 0x00484381.  THE SHIPPED PAIRING: 0.299 on the HIGH nibble, 0.587 on the LOW one, 0.114 on
          // the MIDDLE one.  Not reordered.  See the header.
          *out = SS_AI_LUM_R * colour.x
               + SS_AI_LUM_G * colour.z
               + SS_AI_LUM_B * colour.y;                        // 0x004843a9
 
          // 0x004843ab.  RELOADED from memory, so the sum is rounded to single precision first.
          *out = *out * SS_AI_LUM_GAIN;                            // 0x004843b3
 
          return true;                                                // 0x004843b5
       }
    }
 
    return false;                                               // 0x004843c8
 }
 
-// OPEN (pass 4, opus): 176/217 (200), unchanged; read again from the bytes, the body is this one but for the two hunks
-// already named.  What the frame shows: each arm's getType() value has its own slot ([esp+4], [esp+0x10]), the terrain
-// arm homes getMaterial's `this` and index ([esp+8], [esp+0xc]) and the interior arm its index ([esp+0x14]): the index is
-// evaluated before the list in both, as the argument of an outer call would be (a terrain/instance-level inline taking
-// the index and doing `getMaterialList()->getMaterial( index )` inside would give that order; none found in darkstar or
-// in this tree's headers; a file-local `ssListMaterial( TS::MaterialList *, int )` at both sites: 141/194).  `xor edx,edx; mov dl,[eax+1]; mov eax,edx` is the byte index widened into such
-// a parameter.
-// OPEN (pass 3, opus): 176/217 (layout 200), unchanged.  Sweep d chain refused: its gain (208) needs `CollisionSurface &collisionSurface = collision.surfaces[ 0 ];` beside a now-dead `materialIndex` local, and `Point3F worldCenter;` hoisted above `if( groundMaterialEnabled )` (exact 176 -> 150: the frame moves away).  Without the dead local: the reference alone 199, getMaterial( collision.surfaces[ 0 ].material ) inline 194, with the hoist 203/204 at exact 150.
-// OPEN (pass 2, Opus): 200/217 unchanged. Tried (grid, both arms together): `int index = gridMaterial->index;` first, `&( *list )[ index ]` in either arm, the interior index inline; a static inline helper (list, index) and (index, list) as probes (no gain, not kept).
-// OPEN: both material arms evaluate the index (gridMaterial->index; collision.surfaces[0].material) before the material-list expression, ours after; tried: named Int32/int/const/UInt32 index locals, split declaration, list local, operator[], (int) cast. Second pass: a named TS::Material & for the result in either or both arms (bytes 824 = original but layout -12), a const/non-const list pointer.
-// OPEN (pass 5, opus): 176/217 (200), unchanged.  `alloc --scratch` #31: one request more in the original since the
-// index's `xor edx,edx` (the widened byte index taken first, as pass 4 says).  Tried in the terrain arm: `GridFile *file =
-// terrain->getGridFile();` before the lookup for all three uses (118/169), the same inside `if( gridMaterial )` (124/176), a
-// `TSMaterialList *list` (129/184), `int index = gridMaterial->index;` (162/186); readlocal/chainsplit/predlocal/asgncond/
-// callargs --climb: nothing.
-// OPEN (colouring pass, opus, 2026-12-02): every named candidate has the original's register (alloc --against): the 200/217 layout is not colouring.
-// OPEN (pass 6, opus): 176/217 (200).  --flow: same computation; --class: the only referents ours alone has are the
-// float constants after the body (shifted 4 bytes).  Not reworked: the terrain arm's widened index (`xor edx,edx; mov dl,..`,
-// ours `movzx`) before the list is still the lead.
-// OPEN (pass 7, opus): 176/217 (200).  The widening `xor edx,edx; mov dl,..` is, by lessons/types.md, a byte read through an
-// accessor returning an int (no such accessor on GridBlock::Material here or in darkstar; --probe-accessor: 1 site, no rise).
... (83 more lines: git diff -W 0155556ae 42a612269 -- src/game/code/ssVehicleRenderImage.cpp)
```

## 49. `PlayerManager::buildScoreboardColumns` 0x0041d32c (src/game/code/PlayerManager.cpp, 522 bytes, was DIFF)

2026-12-03 02:25, merge 64343958a.
- PlayerManager::buildScoreboardColumns matches: one n, for( n = 1; ; ) header loops

```diff
@@ -534,127 +534,111 @@ void PlayerManager::freeScoreboardTables()
 //---------------------------------------------------------------------------------------------
 // 0x0041d2c0 broadcastPlayerInfoToAll, 107 B.  EAX = this, EDX = the rep.  One PlayerInfoEvent (new 0xa8,
 // ctor 0x00422994) per rep in the vector, addressed to that rep's id and carrying the rep's own id, name
 // (+0x04), squad (+0x64) and team mask (+0xa4), posted through the manager's vtable slot 0x54.  The count
 // is re-read every pass.  The setTeam console arm calls it after the rep takes the new mask.
 //---------------------------------------------------------------------------------------------
 //@WRITTEN 0x0041d2c0 PlayerManager::broadcastPlayerInfoToAll
 void PlayerManager::broadcastPlayerInfoToAll( PlayerRep *rep )
 {
    for( Int32 i = 0; i < playerReps.size(); i++ )
    {
       PlayerRep *to = playerReps[ i ];
       PlayerInfoEvent *out = new PlayerInfoEvent( to->id, rep->id, rep->name, rep->squad, rep->team );   // 0x0041d2e0..0x0041d303
       manager->postCurrentEvent( out );                                                                // 0x0041d317
    }
 }
 
 //-----------------------------------------------------------------------------------------------
 // buildScoreboardColumns -- 0x0041d32c.
 //
 //     freeScoreboardTables();
 //     for (n = 1; ; n++) {
 //         sprintf(buf, "$ScoreBoard::PlayerColumnHeader%d", n);      ; fmt at 0x006cb9fc
 //         s = getVariable(gConsole, buf);
 //         <stop when the variable is empty>
 //         push a new char[] copy onto the player header vector;
 //         if (playerHeaders.count >= 0x31) break;                    ; HARD CAP OF 49
 //     }
 //     playerColumnCount = playerHeaders.count;
 //     for each client: client->scoreCells.resizeTo(playerColumnCount);
 //     if (ds:0x006cace8) { <the same again for the team columns> }
 //
 // THE 49 CAP IS A LITERAL `cmp edx,0x31` and is kept: a scoreboard configured with more columns
 // stops at 49 rather than growing.  The variables are numbered from ONE, not zero.
 //
 // [SUPERSEDED round 7E: the pass is now gated on g_ssTeamsEnabled = ds:0x006cace8; see the body.]
 // The trailing team pass is gated on a global byte at 0x006cace8 whose writer has not been found.
 // It is reproduced UNCONDITIONALLY here and the divergence is stated rather than hidden: with the
 // gate unknown, skipping the pass would leave the team columns permanently empty, and there is no
 // evidence the gate is normally clear.  If that global turns out to be a mode flag, this is where
 // to put it.
 //
 // `$ScoreBoard::TeamColumnHeader%d` is the real string from the image, checked before it was used
 // -- it sits beside the player one in .data.  Two MORE variables live there and are NOT read here:
 // `ScoreBoard::PlayerColumnFunction%d` and `ScoreBoard::TeamColumnFunction%d`, both without the
 // leading `$`.  So each column also carries a FUNCTION, presumably evaluated per row to produce the
 // cell.  That half of the model has not been read and is what the empty cells are waiting for.
 //
-// OPEN: 164/184 (layout 184). Player resize loop: original loads the vector data, then playerColumnCount (edx), then indexes [eax+esi*4]; ours indexes first. ssm try: this-> forms, (Int32) cast, headers.size(), named rep local: no change.  Second pass: *( begin() + i ), address()[i], a block-local count (-16): no change.
-// Third pass: `int n` declared in each of the two blocks gives every instruction (layout 184/184, exact 164): the frame
-// differs.  The original has ONE n that stays on the stack (frame 0x108 against our two slots); a single non-volatile `int n`
-// takes a register (142).  The `volatile` that kept one stack slot (exact 183) is gone: it was a stand-in.
-// OPEN (pass 4, opus): class 4, 164/184 (layout 184).  Tried: one function-level `int n` declared before s, after buf, or
-// before buf, assigned `n = 1` in each block (all 142, 564 bytes: n takes a register); the function's `i` reused for both
-// counts (141); `for( int n = 1; ; ) { .. if( size >= 0x31 ) break; }` for either or both loops (151, both: 182); the
-// first block as `if( 1 ) { .. }` and the second wrapped in its own `{ }` (no change).
-// OPEN (pass 5, opus): bytes-first reading agrees with the body (do/while into the body, the vector's `lea edi` before strnew,
-// `&teamScoreCells[ i ]` recomputed each pass, the send loop).  One stack slot for n in both loops while EBX/ESI/EDI/EBP are all
-// taken (this, s, the vector, strnew's copy): no new form tried beyond pass 4's.
-// OPEN (pass 6, opus): one memory n is the whole difference: a function-level `int n;` after buf with `(void) &n;` (n = 1 in
-// each block) MATCH, and so does a function-level `struct { int v; } n;` (n.v = 1, n.v++): an aggregate here gives the
-// original exactly (`mov [esp],1; mov edx,[esp]; inc DWORD PTR [esp]`); one struct per block: 164, as now.  No real class
-// type fits a column number passed to `%d` with `++`: darkstar's 4-byte classes are BitSet32/16 (no ++, unsigned) and
-// iterators.  Left: which real form keeps one function-level counter in memory.
-// OPEN (pass 7, opus): 164/184 (184 layout: only the frame).  `alloc --table` with one function-level `int n;` (n = 1 in each
-// block): n 4 uses ranks #3 and takes EDI over two strnew temporaries (3.03, EBP in ours); the original needs n below
-// them.  `int n = 1;` at the top for the first loop, `n = 1;` in the team block, declared before or after buf: 118/142.
+// One function-level `n` counts both header loops, each a `for( n = 1; ; )` that breaks at the cap: in a `for` body the
+// strnew temporaries weigh four times as much as in a `do` body and outrank n, which stays in its slot.
 //@WRITTEN 0x0041d32c PlayerManager::buildScoreboardColumns
 void PlayerManager::buildScoreboardColumns()
 {
    Int32 i;
 
    freeScoreboardTables();
 
    const char *s;
    char buf[256];
+   int n;
+   for( n = 1; ; )
    {
-      int n = 1;
-      do
-      {
-         sprintf( buf, "$ScoreBoard::PlayerColumnHeader%d", n++ );
+      sprintf( buf, "$ScoreBoard::PlayerColumnHeader%d", n++ );
 
-         s = Console->getVariable( buf );
-         if( !s || !*s )
-            break;
+      s = Console->getVariable( buf );
+      if( !s || !*s )
+         break;
 
-         playerColumnHeaders.push_back( strnew( s ) );
-      } while( playerColumnHeaders.size() < 0x31 );
+      playerColumnHeaders.push_back( strnew( s ) );
+      if( playerColumnHeaders.size() >= 0x31 )
+         break;
    }
 
    playerColumnCount = playerColumnHeaders.size();
 
    if( playerColumnCount )
       for( i = 0; i < playerReps.size(); i++ )    // R3: the rep vector, as shipped
          playerReps[i]->scoreCells.resizeTo( playerColumnCount );
 
    // 0x0041d421 `mov al,ds:0x6cace8 ; test al,al ; je 0x41d50a` skips the whole team pass
    // (headers, count, cell resize) straight to the send loop; the byte is g_ssTeamsEnabled.
    if( g_ssTeamsEnabled )
    {
-      int n = 1;
-      do
+      for( n = 1; ; )
       {
          sprintf( buf, "$ScoreBoard::TeamColumnHeader%d", n++ );
 
          s = Console->getVariable( buf );
          if( !s || !*s )
... (23 more lines: git diff -W abd467d8d 64343958a -- src/game/code/PlayerManager.cpp)
```

## 50. `ssPostLoadoutActionEvents` 0x0047b21c (src/game/code/ssVehicleModule.cpp, 374 bytes, was DIFF)

2026-12-03 02:25, merge 64343958a.
- ssPostLoadoutActionEvents matches: one slot local for both mounts, DWORD descTag

```diff
@@ -11615,144 +11625,107 @@ static inline float ssScaleRandomDraw( float scale )
 //@WRITTEN 0x0047afe8 Vehicle::maybePostRandomChatMessage
 bool Vehicle::maybePostRandomChatMessage( Int32 baseIndex, Int32 weight,
                                             float probability, float loudnessScale, Int32 senderOverride )
 {
    // 0x0047afff..0x0047b021: one chain, every failing test leaves through the same `xor eax,eax`.
    if( !gCampaignRoster.saveGameLoaded                          // 0x0047aff8 -- THE DEATHMATCH EXIT
        || probability == 0.0f                                   // 0x0047b001, x87 `je`
        || !gSquawkEnabled                                       // 0x0047b00f
        || !chatterAllowed )                                   // 0x0047b019
       return false;
 
    if( pilotRecord && pilotRecord->recordId != 0 && pilotRecord->recordId < 16 )   // 0x0047b032 / 0x0047b03d / 0x0047b049, `cmp ecx,0x10 ; jge`
    {
       // The live-slot count is in line twice (0x0047b04f..0x0047b08e, again at 0x0047b0a1..0x0047b0e0).
       if( ssCountLiveChatterSlots() != 0 && probability != 1.0f )   // 0x0047b091 / 0x0047b09f
          probability = probability / (float) ssCountLiveChatterSlots();   // 0x0047b0e7, `fdivr`
 
       // The span weight / probability is the inline's `scale` (its slot at [ebp-0xc]).
       float draw = ssScaleRandomDraw( (float) weight / probability );   // 0x0047b0f3..0x0047b117
 
       if( (float) weight > draw )                              // 0x0047b126, `jbe` leaves
       {
          const Int32 index = (Int32) draw;                     // 0x0047b12f, `_ftol`
 
          PlayerManager *players = PlayerManager::get( getManager() );
 
          // The cast result is dereferenced at 0x0047b16a without a null test in the shipped routine.
          for( PlayerRep **it = players->playerReps.begin(); it != players->playerReps.end(); it++ )
          {
             PlayerRep *rep = *it;
             Int32 speaker = rep->id;                           // 0x0047b172, rep->id
 
             const float loudness = ssScaleRandomDraw( loudnessScale );
 
             ssPostChatMessage( getManager(), speaker, senderOverride ? senderOverride : getId(),
                                0, pilotRecord->quickChat[ baseIndex + index ], loudness );   // 0x0047b19d..0x0047b1c9
 
             damageChatterTimer.reset();           // 0x0047b1d4
             chatterTimer.reset();           // 0x0047b1df
             return true;                                        // 0x0047b1e4
          }
       }
    }
 
    return false;                                                   // 0x0047b203
 }
 
-// OPEN: 69 of 128.  The original keeps the slot pointer in ebx (also `rec`, and the inline's index) and leaves `inRun` in memory
-// ([ebp-0xd], `inc BYTE PTR`); ours gives ebx to inRun.  MATCH (128 of 128) is reached by three dead uses: `(void) slot;` in the
-// `if( !inRun )` branch, `const Int32 code = rec->code;` before the null test, and `(void) rec;` after it.  Not committed (a contortion):
-// the original has one more use of slot and of rec that the compiler folds away, and I could not find the natural statement.  Also
-// tried: one `slot` variable for both uses, bool/char/Int32 inRun, slot declared first, loop shapes, all 24 orders of the first four
-// declarations, a dead `firstSlot = slot` local (same as the (void)), --probe.  2026-11-24: as a Vehicle member
-// (postLoadoutActionEvents( float )) and mountSlotAt written as if / return: both unchanged (69/110).
-// OPEN (pass 3, opus): 69/128 (110 layout).  --flow: the same blocks; its `!= 0` on a merged value at 0x0047b27a is inRun
-// read from its slot (`mov dl,[ebp-0xd]; test dl,dl`) against ours in EBX, and the findRegistryEntryByKey argument lines
-// are kuna's view of EAX: allocation, not computation.  --shapes --climb --beam 3: best 71/112 by declaring `UInt8 inRun`
-// first (the sweep's chain too); not kept, the frame (inRun at [ebp-0xd], after count) says it is declared last.
-// OPEN (pass 2, opus): 69/128 (110 layout).  `(void) &inRun;` puts inRun in its slot with `inc BYTE PTR` as the original has it, but
-// then count leaves its slot for EDI (61/100); `(void) &inRun; (void) &count;` (and `&first`) 57/100.  So the address-taken pattern
-// is not it here: the original keeps count in a slot too, which the dead-use MATCH above explains better.
-// OPEN (pass 4, opus): 69/128 (110), unchanged; written again from the bytes, the body is this one (--flow: the same blocks).
-// The table (alloc): inRun 8.01 ranks just above slot 8, so inRun takes EBX (the only callee-saved byte register) and slot
-// EAX; the original ranks slot first, slot takes EBX and inRun, with no byte register left, stays in [ebp-0xd] (the 10 bytes
-// the original is longer are those memory accesses).  --solve (140 compiles): not solved by priorities, best 82/128 with rec
-// not a candidate.  Tried: `++inRun`, `inRun += 1`, `inRun == 0`, the else arm as `continue;` + `if( inRun ) break;` or
-// as a braced block (all the same code); no slot local (67/108); `Int32 code = vehicle->mountSlotAt( first + sample )->code;`
-// for rec (73/114 but 362 bytes, away from 374: not kept).
-// OPEN (pass 5, opus): 69/128 (110), frame 72 against the original's 76.  `alloc --frame` reports "a 9-byte home before
-// `run`", a mispairing: the original's slots are run -4, first -8, count -0xc, inRun -0xd (1 byte), value -0x14, ev -0x4c,
-// i.e. ours plus inRun in memory: the same allocation question as above (slot must outrank inRun for EBX), nothing new to try.
-// OPEN (pass 6, opus): an aggregate inRun is not it: `struct { UInt8 v; } inRun;` and `struct { bool v; }` (inRun.v++ / = true)
-// 61/128 (100 layout), the same object as `(void) &inRun;`: inRun's accesses become the original's (`inc BYTE PTR`) but count
-// leaves its slot for EDI and the loop test turns (`cmp edi,ebx; jle`) where the original keeps count in [ebp-0xc] and i in
-// EDI.  No BitSet8 exists (darkstar has BitSet16/32 only).  The dead-use MATCH above (slot and rec mentioned once more) and
-// HudMtrWeapDisplay::onAdd's identical loop (a `(void) slot;` after the call matches there) point at slot's live range.
-// OPEN (colouring, 2026-12-02): `DWORD descTag = ssDescribeSingleMountedType( slot ); if( descTag == 0 )` (what matched
-// HudMtrWeapDisplay::onAdd's twin loop) gives slot the call's constraint (69 -> 76/128 exact, 108 layout, 368 bytes): then
-// slot (8) and the byte inRun (8.01) both want EBX, the one free byte-capable callee-saved register, and inRun ranks
-// above: slot is evicted.  The original also needs slot above inRun (one more use of slot or one fewer of inRun);
-// `inRun = 1` / `= true` for `inRun++` with it: 78/110, no.
-// OPEN (pass 7, opus): colouring: grid (--combine) of the twin's `DWORD descTag = ..; if( !descTag )` (76 exact, 108 layout, 368 B), `bool inRun = false` (the same code as UInt8), `DWORD code = rec->code; if( code == 0 ) .. findRegistryEntryByKey( code )` (70/111, 362 B), both (77/109, 366 B): none raises layout and keeps the size; slot still ranks below inRun.
-// OPEN (1.004, opus): Starsiege_1004.exe 0x0047b9a4 is this body instruction for instruction (one member offset, +0x04 to +0x0c); inRun is in memory there too: no evidence on why.
-// OPEN (pass 8, opus): 69/128 (110).  Read whole: the callee-saved registers are ESI vehicle, EDI i, EBX slot (EBP is shut:
-// `sample` arrives on the stack), so run, first, count and the byte inRun are all homed; ours gives EBX to inRun (8.01) and
-// slot (8) ECX: slot must outrank inRun AND be refused a scratch register (the call's constraint).  The sweep's lead (a
-// `{ UInt8 inRun = 0; for( .. ) .. }` block, 71) is a block made only for a label: not kept.  Tried: `MountPoint *slot;`
-// declared at the top before or after inRun, assigned in the loop (69, the same code).  Untried: a natural second use of slot.
+// One `slot` serves the scan and the chosen mount (EBX in both: its uses outrank the byte `inRun`, which stays in [ebp-0xd]),
+// and the description is a `DWORD` as in HudMtrWeapDisplay::onAdd's twin loop (the conversion keeps slot out of EAX..ECX).
 //@WRITTEN 0x0047b21c ssPostLoadoutActionEvents
 void ssPostLoadoutActionEvents( Vehicle *vehicle, float sample )
 {
    Int32 run   = 0;                                                          // [ebp-0x4]
    Int32 first = 0;                                                          // [ebp-0x8]
    const Int32 count = vehicle->vehicleDefinition->mountPointDefinitions.size();       // 0x0047b231
    UInt8 inRun = 0;                                                          // [ebp-0xd]
+   MountPoint *slot;
 
    for( Int32 i = 0; i < count; i++ )
    {
-      MountPoint *slot = vehicle->mountSlotAt( i );                         // 0x0047b24f
-      if( ssDescribeSingleMountedType( slot ) == 0 )                         // 0x0047b26e
+      slot = vehicle->mountSlotAt( i );                                      // 0x0047b24f
+      DWORD descTag = ssDescribeSingleMountedType( slot );                   // 0x0047b26e
+      if( !descTag )
       {
          if( !inRun )
          {
             first = i;                                                       // 0x0047b27e
             inRun++;
          }
          run++;                                                              // 0x0047b284
       }
       else if( inRun )
          break;                                                              // 0x0047b28e
    }
 
    if( !( (float) run > sample ) )                                           // 0x0047b29b `jbe`
... (34 more lines: git diff -W abd467d8d 64343958a -- src/game/code/ssVehicleModule.cpp)
```

## 51. `Navigation::buildNavigationGrid` 0x00488224 (src/game/code/ssNavigation.cpp, 1896 bytes, was DIFF)

2026-12-03 02:25, merge 64343958a.
- Navigation::buildNavigationGrid matches: clearing loop on a, own lattice inner counters

```diff
@@ -1105,223 +1105,165 @@ Navigation::~Navigation()
 //=============================================================================================
 //   0x004881bc   Navigation::markGridRectInBitmask   104 bytes
 //=============================================================================================
 // Sets, in cellSeenMaster, every bit (y * 192 + x) of the grid rectangle spanned by two world points.
 //@WRITTEN 0x004881bc Navigation::markGridRectInBitmask
 void Navigation::markGridRectInBitmask( const Point2F &a, const Point2F &b )
 {
    Point2I lo;
    Point2I hi;
 
    ssNavWorldToGridCoords( &a, &lo );
    ssNavWorldToGridCoords( &b, &hi );
 
    for( Int32 y = lo.y; y <= hi.y; y++ )
       for( Int32 x = lo.x; x <= hi.x; x++ )
          cellSeenMaster.set( y * GridWidth + x );
 }
 
 
 //=============================================================================================
 //   0x00488224   Navigation::buildNavigationGrid   1,896 bytes
 //=============================================================================================
 // Event 0x443.  Finds the terrain, rebuilds the 64 x 64 cell table (highest ground per cell, the four step
 // costs to the next cells), runs createNavGridCells, clears the seen-mask, then seeds the point graph:
 // a 40-point ring of radius 4096, a 5 x 5 lattice (pitch 16 from 64), a 5 x 5 lattice (pitch 256 from -640),
 // each linked to its neighbours; points 25..34 are removed again and the rectangle
 // (-24575,-4096)..(-8192,4096) is marked in cellSeenMaster.
-// OPEN: second pass: `cells[ i ].x` written four times with no pointer (layout 523, worse), --probe, --permute of the loop's statements: none.
-// OPEN: only the cell-clearing loop differs: the original keeps i in esi and the cell pointer in a stack slot; ours
-// the reverse (also tried: static inline helpers by pointer/reference, inlines returning a reference, the pointer
-// declared at function/block scope or shared with the edge-cost loop, i at function scope).
-// OPEN (pass 2, opus): unchanged, 474/557 (532 layout).  Tried, as one grid: the clearing loop's counter shared with the height loop
-// (`Int32 x, y;` before it, `for( x = 0; x < 0x1000; x++ )` then `for( y .. ) for( x .. )`; `Int32 y;` counting both; `Int32 i;`
-// counting the clear and the height loop's rows): none moves (all 474/532).
-// OPEN (pass 3, fable): unchanged.  The original computes &cells[ i ] once per pass, stores it to a slot and loads it afresh
-// before EVERY use, with a fresh `xor r,r` for each zero (edx/ecx, eax/edx, ecx/eax): the pointer is not a register candidate
-// at all, as the delete temporary beside it is not.  It is not a matter of weight: bare `i;` two, three or five times in the
-// body gives the counter ESI and the pointer another register (1864 bytes), never the slot.  Tried: `GridCell &c = cells[ i ];`
-// (the code as now), `cells[ i ].x` at each use (ESI for i, but the index is recomputed per use, 523), a member inline
-// `GridCell::clear()` called as `cells[ i ].clear()` and through the pointer (the code as now), the counter as the function's
-// `a` or `b` or one shared with the lattice loop's `c` (worse), `Int32 i;` declared before `block` (464 exact, 532).
-// What would keep a pointer in memory and was not tried: an explicit destructor call or placement new on the cell (GridCell
-// has no destructor here although the header's comment speaks of one), a pointer whose address is passed on.
-// OPEN (pass 5, opus): 474/557 (532), unchanged.  Sweep d: `for( Int32 y = 0; 256 > y; y++ )` gives 529/557 (532) and the original's 1896 bytes: the height loop compiles the same either way (`cmp edi,0x100; jl`), only the clearing loop above changes (i in esi, the cell pointer to a slot, as the original); `256 > x` on the inner loop 528, both 475.  Not kept: no loop in Tribes, darkstar or this tree writes a numeric bound first, so it is a weight locator, not the studio's text; `y <= 255` and `y < CellWrap` do not do it (469-473).
-// OPEN (pass 4, opus): --flow names only this loop (`cells + i*0x1c + 0x18` 2 x against 3, the store after the delete through
-// the reloaded slot): the computation is the same; what differs is the cell pointer in [esp+0x14].  Not reworked this pass.
-// OPEN (pass 6, opus): nothing here walks: the clearing loop's `c = &cells[ i ]` is per pass, as the original's; the difference is
-// still which of i and c takes ESI (ours c, the original i, c in the slot).  Not reworked.
-// OPEN (pass 7, opus): 474/557 (532).  `alloc --scratch` #19 (the counter's zero EDX, "a candidate") is the same i/c choice.
-// Tried again: `GridCell &c` (the code as now), `cells + i` (same), `cells[ i ].x` at each use (341/523), an unguarded
-// `delete c->links;` (469/527, 1884 B).  Pass 5's `256 > y` locator says one more candidate in the height loop is the lever.
-// OPEN (pass 8, opus): no strength reduction on either side: `&cells[ i ]` used as a value is never reduced (the `shl 3; sub;
-// shl 2; add; add` every pass is that), reference/BCC32-ALLOCATOR.md "Loop strength reduction".  `ssm alloc`: i is #33 of 64
-// (6.55: the loop is in `if( terrain )`), below the cut; c #28/#29 (12.6) above it; the original has c below i.  `(void) &c;`
-// (a locator: c quartered) 347/539, 1924 bytes: not it.
-// OPEN (1.004, opus): 1.004 0x0048a45c: the same code (offsets only): no evidence.
-// OPEN (the cut, 2026-12-02): `if( !terrain ) return;` with the body unnested doubles every weight (i 13, c 22): the same
-// object.  i (c2) and the clearing c (c0) are loop-pass entries; the original needs i above the cut and c homed.
-// OPEN (pass 9, opus): cut: c (c0, 11.09, #29, ESI) in, i (c2, 6.55, #33) out in ours; the original the reverse.  The
-// debugged compile does not see what the object compile does here: with pass 5's `256 > y` locator `ssm tu` gives 529/557
-// (i ESI, c in the slot, 1896 bytes), but `order.py`/`ssm alloc --sub` on the same text print the base table unchanged and
-// their -S listing still has c in ESI; so the table that gives the original is not readable with these tools until the
-// two compiles agree (reported).  No source form tried this pass.
-// OPEN (pass 10, opus): 474/557 (532).  PROVEN: `alloc --rewrite '-c0,c2@29'` (or 'c2@20,-c0') MATCH: the clearing loop's
-// c (c0, 11.09, #29) below the cut AND i (c2, 6.55, #33) above it; `-c0` alone 539 (block, 9.07, then takes #30) and
-// `c2@29` alone 525.  So in the original i outweighs block (9.07: two loop mentions more) and c weighs less than i.
-// Pass 9's reading is resolved: `256 > y` scores 529 exact but 532 layout-blind (only offsets move), and the debugged table
-// is the same as the base's.  Tried: `cells[ i ].height = 0; cells[ i ].roughness = 0;` before `GridCell *c = &cells[ i ];`
-// (547 layout, but 1912 bytes: the index is recomputed), `cells[ i ].links` for the test or the store (526-546, 1904-1924).
-// Left: a form that moves two loop mentions from c to i with no code (the original computes &cells[ i ] once per pass).
-// OPEN (pass 11, opus): 474/557 (532).  `-c0,c2@29` re-proved MATCH on this text.  In weights: c (c0, made before i by the
-// loop pass) = def + height + roughness + test + store at 2.02 and the delete at 1.01 = 11.09; i (c2) = 0.50 + test, ++ and
-// index at 2.02 = 6.55.  i must end ABOVE c (c wins every tie) and c must fall out: i needs three more loop mentions with
-// no code (to 12.6), or c one fewer (9.07, then out behind @temp30) with i two more.  Every one of c's six mentions is a
-// reload of [esp+0x14] in the original, so c's count is right; the extra weight on i must cost no code.  Tried: `cells[ i ]`
-// at every use (341/523: the index folds into [ebx+eax*4+K]), in the links test only (468/527); the height loop with a
-// named Height *, Point2I, GridCell *cell or row local (499-531); the clearing counter as the function's `a` (344/525),
-// with `256 > y` too.  The `256 > y` locator (529/532, 1896 B) fixes the frame elsewhere but leaves c in ESI and i in
-// its slot: it is not this target.  `alloc --solve` (397 compiles): nothing.
-// OPEN (pass 12, opus): 474/557 (532).  The clearing counter is the function's `a` (ESI, as the ring and lattice loops'
-// `a`): `Int32 a;` moved above it and `for( a = 0; a < 0x1000; a++ ) { GridCell *c = &cells[ a ]; .. }` (344/525 alone)
-// needs only c out: `--rewrite -c0` (or `c0@31`, or two pads above c) MATCH, and the locator `(void) &c;` after c's
-// definition gives MATCH 557/557 (not committed).  So the original has the clearing c in memory and the counter shared
-// with `a`.  By weight c (5 x 2.02 + 1.01 = 11.09) must fall below @temp30 (10.08, made after c): the body has no test
-// before the stores, so no fold can halve them; the loop is a `for` (a `do` body is not made by the loop pass, which moves
-// the coarse array's entry under 32 and turns on its strength reduction: 500/521, 1840 B).  Left: the natural form that
-// takes c's address or binds a `GridCell *&` to it, or two no-code entries above 11.09.
+// The clearing, ring and node loops count with the function's `a`; each lattice's inner loop has its own counter (two
+// entries above the clearing loop's `c`, which then falls below the 31-entry cut and is homed, as in the original).
 //@WRITTEN 0x00488224 Navigation::buildNavigationGrid
 void Navigation::buildNavigationGrid()
 {
    terrain = dynamic_cast<SimTerrain *>( manager->findObject( 8 ) );
 
    if( terrain )
    {
       GridBlock *block = terrain->getGridFile()->getBlock( Point2I( 0, 0 ) );
+      Int32 a;
 
-      for( Int32 i = 0; i < 0x1000; i++ )
+      for( a = 0; a < 0x1000; a++ )
       {
-         GridCell *c = &cells[ i ];
+         GridCell *c = &cells[ a ];
 
          c->height = 0;
          c->roughness = 0;
          if( c->links )
             delete c->links;
          c->links = 0;
       }
 
       for( Int32 y = 0; y < 256; y++ )
          for( Int32 x = 0; x < 256; x++ )
          {
             float h = block->getHeight( 0, Point2I( x, y ) )->height;
             Int32 k = ( y >> 2 ) * CellWrap + ( x >> 2 );
 
             if( cells[ k ].height < h )
... (115 more lines: git diff -W abd467d8d 64343958a -- src/game/code/ssNavigation.cpp)
```

## 52. `Damage::repair` 0x00463ee8 (src/game/code/ssDamageCtor.cpp, 504 bytes, was DIFF)

2026-12-03 01:49, merge abd467d8d.
- Damage::repair matches: self arm first, else-if after the fill, locals in place

```diff
@@ -619,320 +619,264 @@ void Damage::destroyEntry( Damage::Component *entry )
 //---------------------------------------------------------------------------------------------
 // 0x00463b7c "computeWeaponSpreadFalloff" -- THE APPLIER, 876 real bytes (844 code, a 6-arm jump
 // table at 0x00463c69 read as data, and the pool 0.0f / 0.01f / 1.0f at 0x00463edc..0x00463ee7).
 //     eax damage   edx entry   ecx ctx   stack: count, type, amount (see ssTickDamageSlot08)
 //
 //   0x00463b8d  destroyed (+0x20) -> return, nothing else
 //   0x00463ba6  ctx: share = amount * ctx+0x158 ; amount -= share ; taken = share ;
 //               amount *= ctx+0x160
 //   0x00463bdd  damage+0x07 = 1 (changed), UNCONDITIONALLY
 //   0x00463be1  THE ARMOR ARM, armor && armor cur > 0:
 //       touch the entry; channel weights = ctx ? ctx+0x144/0x14c/0x148/0x150 :
 //       one-hot by type (jump table: 1,3 -> A; 2,5 -> B; 4 -> C; 0 and anything else, UNSIGNED
 //       `ja`, -> D); frac = ( max > 0 ? cur / max : 0 ) / (float) count;
 //       r = applyWeaponSpreadModifiers( [damage+0xb0], &amount, ctx ? [ctx] : -1, cur, frac,
 //       A, B, C, D ) -- it FILTERS amount in place and returns the excess;
 //       armor cur -= amount ; apply( armor owner, ctx, amount, type, 1 ) ; amount = r
 //   0x00463d27  ctx && ctx+0x160 > 0.01f -> amount /= ctx+0x160
 //   0x00463d51  taken += amount ; start = Random(0x736eac).getInt( links )  (links read FIRST)
 //   0x00463ec0  THE STRUCTURE ARM, while taken > 0:
 //       slot = 0 on the FIRST visit (old cursor 0); else ( ++cursor + start ) % ( links + 1 ) --
 //       the INCREMENTED cursor, signed idiv (0x00463d95..0x00463da2)
 //       slot 0: rem = cur - taken, and anything not above 1.0f is ZERO (0x00463dc3 `ja` keeps it):
 //               rem > 0 -> cur -= taken ; else overflow = taken - cur, cur = 0, destroy (slot
 //               +0x14), overflow > 0 && parent != -1 -> apply( entries[parent], overflow ).
 //               Then touch the entry and RETURN.
 //       slot k: link k-1: taken < link cur -> link cur -= taken, apply( link entry, taken ), RETURN;
 //               else link cur > 0 -> v = link cur, link cur = 0, apply( link entry, v ),
 //               taken -= v, and LOOP.
 // Every compare is `fcomp ; fnstsw ; sahf ; j..`; the C spellings lower to the same predicates
 // under Borland, NaN included (setFacingFromVector2D's note above).
 //---------------------------------------------------------------------------------------------
 //@WRITTEN 0x00463b7c Damage::apply
 void Damage::apply( Damage::Component *entry, SSDamageContext *ctx,
                           float amount, Int32 type, Int32 count )
 {
    if( entry->queued != 0 )                                        // 0x00463b92
       return;
 
    float amt   = amount;                                               // [ebp-0xc], 0x00463b9d
    float taken = 0.0f;                                                 // [ebp-0x10]
 
    if( ctx != 0 )                                                      // 0x00463ba6
    {
       const float share = amt * ctx->share;                      // 0x00463bb0
       amt  -= share;                                                   // 0x00463bbc, fld share ; fsubr amt
       taken = share + taken;                                           // 0x00463bc5
       amt   = ctx->scale * amt;                                  // 0x00463bd4
    }
 
    this->anyChanged = 1;                                             // 0x00463bdd
 
    Damage::Configuration *armor = entry->armor;                                    // 0x00463be1
    if( armor != 0 && armor->cur > 0.0f )                        // 0x00463bf8, jbe
    {
       if( !entry->changed )                              // 0x00463bfe..0x00463c0b
       {
          changedCount++;
          entry->changed = 1;
       }
 
       float wA, wB, wC, wD;                                            // [ebp-0x18/-0x1c/-0x20/-0x24]
       if( ctx != 0 )                                                   // 0x00463c12
       {
          wA = ctx->weightA;                                        // 0x00463c19
          wB = ctx->weightB;                                        // 0x00463c25
          wC = ctx->weightC;                                        // 0x00463c31
          wD = ctx->weightD;                                        // 0x00463c3d
       }
       else
       {
          wA = wB = wC = wD = 0.0f;                                     // 0x00463c48..0x00463c57
          switch( (UInt32) type )                                       // 0x00463c5d, `ja` unsigned
          {
             case 1: case 3:  wA = 1.0f;  break;                        // 0x00463c81
             case 2: case 5:  wB = 1.0f;  break;                        // 0x00463c8a
             case 4:          wC = 1.0f;  break;                        // 0x00463c93
             default:         wD = 1.0f;  break;                        // 0x00463c9c (0 and > 5)
          }
       }
 
       Damage::Configuration *a = entry->armor;                                     // 0x00463ca3, re-read
       float frac = 0.0f;                                               // 0x00463ca8
       if( a->max > 0.0f )                                       // 0x00463cb7, jbe
          frac = a->cur / a->max;                         // 0x00463cbc
       frac = frac / (float) count;                                     // 0x00463cc2, fild ; fdivr
 
       const float excess = ssApplyWeaponSpreadModifiers( this->armorRecord, &amt,
                                                          ctx ? ctx->damageTag : -1,   // 0x00463ce0..0x00463ceb, after the pushes
                                                          a->cur, frac,
                                                          wA, wB, wC, wD );    // 0x00463cfa
 
       a->cur -= amt;                                                   // 0x00463d05, fld amt ; fsubr
       apply( a->containee, ctx, amt, type, 1 );   // 0x00463d1e, [vtbl+0x08]
       amt = excess;                                                    // 0x00463d24
    }
 
    if( ctx != 0 && ctx->scale > 0.01f )                          // 0x00463d40, jbe
       amt /= ctx->scale;                                            // 0x00463d4b, fld scale ; fdivr
 
    taken = amt + taken;                                                // 0x00463d54
    // Darkstar's Random::getInt( min, max ): its `register int range = max - min` is the copy shipped spills (0x00463d62).
    const Int32 start = gSsDamageApplierRandom736EAC.getInt( 0, entry->attached.size() );   // 0x00463d5f..0x00463d81
 
    while( taken > 0.0f )                                               // 0x00463ecc, ja
    {
       Int32 slot = 0;                                                  // 0x00463d89
       const Int32 old = entry->repairCursor;                             // 0x00463d8b
       entry->repairCursor++;                                             // 0x00463d8e
       if( old != 0 )                                                   // 0x00463d93
          slot = ( entry->repairCursor + start ) % ( entry->attached.size() + 1 );  // 0x00463da2
 
       if( slot == 0 )                                                  // 0x00463da8
       {
          float rem = entry->curHits - taken;                        // 0x00463db1
          if( !( rem > 1.0f ) )                                         // 0x00463dc3, ja keeps
             *(Int32 *) &rem = 0;                                       // 0x00463dc7
 
          if( rem > 0.0f )                                              // 0x00463dd6, jbe
             entry->curHits -= taken;                                  // 0x00463ddb, fld taken ; fsubr
... (220 more lines: git diff -W 6abbe5fc8 abd467d8d -- src/game/code/ssDamageCtor.cpp)
```

## 53. `StaticShape::playingAnimationsChanged` 0x004525b0 (src/game/code/ssShapeObject.cpp, 131 bytes, was DIFF)

2026-12-03 00:05, merge 6abbe5fc8.
- playingAnimationsChanged matches: playing flag declared before the loop, else arm

```diff
@@ -863,127 +863,68 @@ void StaticShape::buildGeneratedPartInstance( ResourceManager *resourceManager )
 //@WRITTEN 0x004524d0 StaticShape::animationParamsChanged
 void StaticShape::animationParamsChanged()
 {
    for( Int32 i = 0; i < getMaxAnimations(); ++i )
    {
       TS::ShapeInstance::Thread *thread = m_parts[ i ].m_thread;
       if( thread )
       {
          shapeInstance->DestroyThread( thread );                    // 0x004524e3..0x004524f6
          m_parts[ i ].m_thread = 0;
       }
       m_parts[ i ].m_animationTime = -1.0f;                         // 0x004524fa
    }
 
    if( shapeInstance )
    {
       for( Int32 i = 0; i < getCurrNumAnimations(); ++i )
       {
          const SimTSShape::AnimationParams &params = m_animParams[ i ];
          Part &part = m_parts[ i ];
          part.m_thread = shapeInstance->CreateThread();
          part.m_animationTime = manager->getCurrentTime();
          part.m_thread->SetSequence( params.seqIndex, 0.0f, true );
          const float timeScale = shapeInstance->getShape().getSequence( params.seqIndex ).fDuration /
                                  params.animDuration;
          part.m_thread->setTimeScale( timeScale );
          part.m_thread->SetTime( 0.0f );
       }
    }
 }
 
-// OPEN: `1 << i` written twice (one CSE temporary, as shipped) instead of a `bit` local: 27/48, all instructions
-// right but changed/bit/this in bl/esi/eax where the original has al/ebx/esi (`changed` is no register
-// variable there).  ssm try: changed/helper types (31), for/nested-if forms (23), reassigned parameter (19),
-// `(void) x` probes on this/changed/i/bit (13): nothing moves `changed` out of bl.
-// OPEN (pass 2, opus): 27/48 (32 layout); tried: --probe (`(void) part;` 32/34 but spills `changed` to [esp]); grid of
-// `m_parts[ i ].m_animationTime = ...` without the reference x `for( int i` x `const UInt8` / `int changed` (best 29/34 with
-// `int changed`, frame and `changed` still wrong); plain `( changed & ( 1 << i ) )` / `!= 0` tests in place of
-// ssAnimBitSet(..) == true (worse, 21-24).
-// OPEN (pass 3, fable): unchanged, 27/48.  The original moves this to esi at entry and keeps `changed` in al across the whole loop
-// (`mov edi,eax; and edi,0xff` per test), i.e. this outranks changed and changed takes the freed eax.  Tried: no `changed` at all
-// (`getPlayingAnimations() ^ oldPlaying` in the test and in the loop: 13, 140 bytes, recomputed each time), `UInt8 changed; if(
-// ( changed = .. ) == 0 ) return;` (27), the body inside `if( changed ) { .. }` (27).  Untested: the loop as an inline member
-// taking the changed mask by value.
-// OPEN (pass 4, fable): unchanged, 27/48, 127 against 131 bytes.  `ssm live`: EAX this to the end, EBX changed, EDX i, ECX part;
-// the shared `1 << i` (ESI) is not listed.  The original: EDX i, ECX part, EBX the shift, ESI this, EAX changed.  The four
-// bytes are `mov esi,eax` / `mov eax,esi`: this leaves EAX although nothing but the last call needs it.  By the model that is
-// the shift placed BEFORE changed (taking EBX), changed then needing a byte register with only AL left, and this evicted to the
-// next free one (ESI).  A bare `this;` after setMaskBits gives 131 bytes but another allocation (this EBX first, changed DL by
-// `xor dl,al`, i EAX, shift ESI: 27 layout), so a life across the call is not it; `this;` in the return arm or at the loop's
-// top: no change.  Lowering changed or raising the shift did not reorder them: the first test as `( ( changed & ( 1 << i ) )
-// != 0 ) == true`, operands swapped, `bool( changed & ( 1 << i ) ) == true`, the helper's arguments swapped, the same four for
-// the second test (14 combinations: all the code as now, so an inline's argument copy did not weigh here); `int bit = 1 << i;`
-// / `UInt32 bit` in the loop with either test form (123 / 119 bytes: bit takes ESI and the copies go), each with and without
-// the part reference and `for( int i`.  The model's order (i, changed, shift) holds for ours; what puts the shift first in the
-// original is not found.  Also no change: `UInt8 changed = getPlayingAnimations(); changed ^= oldPlaying;`, `= changed ^
-// oldPlaying`, `= oldPlaying; changed ^= getPlayingAnimations();`, one or two bare `changed;` after the definition, each with
-// `if( changed == 0 )` and `for( int i`.  (simTSShape.cpp, the same author: `if( x == true )`, `bool( x ) == true`, `int bit = 1 << index;`.)
-// OPEN (pass 6, opus): 27/48 (32 layout).  Written again from the bytes, it is this body (changed = playing ^ old, one shared
-// `1 << i` temporary, two `bool(..) == true` tests, playing re-read in the loop, the count re-read each test).  `ssm alloc
-// --against --solve`: MATCH when `this` (priority 15.01) ranks below the shift temporary @temp2 (8): the original's `this`
-// weighs about half ours, i.e. its loop does not count `this` per member access the way ours does (getters, m_parts[ i ],
-// manager): look for a form whose loop reaches the members through something other than `this` mentions (an inline taking
-// the shape, a pointer the loop does not name).  --shapes --climb: only `changed = old; changed ^= ..` (dist 28 -> 26, same score).
-// OPEN (pass 5, opus): unchanged, 27/48.  `ssm live --against`: `ESI = this [ours EAX], EAX = changed [ours EBX]`; the shift
-// is a statement value (`inside: ESI [original EBX]`), not a ranked candidate, so the original's EBX is free of any global
-// candidate: its global set is i EDX, part ECX, this ESI, changed AL, and the statement values take EBX then EDI.  So the
-// question is only why `this` leaves EAX: the model's one rule for that (a life across a call) gives `this` EBX (`this;`
-// after setMaskBits).  Locators: `(void) part;` (part 3 loop mentions) puts the shift in EBX as shipped but `changed` in a
-// slot (32/48); with `{ this; return; }` in the early return, `this;` after setMaskBits, or `changed;` before the test, in a
-// --combine grid: nothing better.  Tried also `if( changed ) { loop; setMaskBits(); }` (the same registers), `Int32 i` /
-// `int i`, `UInt8` / `const UInt8` / `UInt32` / `int changed` with `!changed`, `changed == 0`, `changed == false`: 28/48 with `UInt32
-// changed` (123 bytes), 29/48 with `int changed` (125 bytes): neither keeps the original's byte register.  m_playingAnimations / m_currNumAnimations
-// are private to SimTSShape, so the getters stand.
-// OPEN (pass 7, opus): 37/48 (41 layout), from 27, with the two tests as named UInt8 locals (wasChanged, then playing inside its
-// arm; the form of the matched loop at 0x00455170).  this ESI and changed AL now as shipped; left: the shift sits in EDI and the
-// zero-extended `changed` in EBX, the reverse.  `alloc --solve`: MATCH when playing (4.01: def + use in the arm) outranks wasChanged
-// (8: def + use at loop level), 3.99 short.  Tried: `if( wasChanged == false ) continue;` / both tests as `!= true` continues (32),
-// `playing = wasChanged == true && ..` (27), bool / non-const types and bare `if( x )` tests (35-37), `int bit = 1 << i` (23),
-// `? true : false` (35), no reference for part (37); --shapes --climb: nothing; the matched loop's spellings (`== 1`, `i++`, the
-// part reference first in the body): 37 or worse.
-// OPEN (pass 8, opus): colouring (model right in all 8): @temp5 (the shared `1 << i`, con 0x10c4: ECX refused, demand 2, byte
-// demand 1) conflicts with i EDX, this ESI, wasChanged ECX, changed EAX; at its turn the only free byte register is EBX, so the
-// byte rule leaves it ESI/EDI/EBP: EDI, and the zero-extended `changed` takes EBX.  The original's EBX needs temp5 coloured
-// while a second byte register is free: wasChanged out of the top three (below temp5), or not conflicting with temp5.
-// Tried: wasChanged inline in the test as `( .. != 0 ) == true` / `bool( .. ) == true` (32), `!= 0` (28); one shared `UInt8 set`
-// for both flags (the same code as now, 41); `( wasChanged = .. ) == true` (32).
-// OPEN (pass 9, opus): 37/48 (41), 127 bytes against 131.  --flow: same computation; the bytes: the shared `1 << i` in EBX,
-// a copy in ECX ANDed with `changed` zero-extended into EDI (`mov edi,eax; and edi,0xff`, the 4 bytes ours lacks: ours
-// `xor ebx,ebx; mov bl,al`).  Tried: `bool wasChanged = ..; if( wasChanged == true && ( ( ( 1 << i ) & getPlayingAnimations() )
-// != 0 ) == true )` 37/42 at 132 bytes but the shift is no longer shared (recomputed for the second test): not kept; its
-// spellings (UInt8/const bool, `!= false`, operands swapped) 36-37; both tests in one `&&` with no locals, `bool(..) == true`
-// or `!= 0 ) == true` (27/32); both locals before one `&&` (32/36); one `UInt8 isSet` reassigned (27/32).
 //@WRITTEN 0x004525b0 StaticShape::playingAnimationsChanged
 void StaticShape::playingAnimationsChanged( const UInt8 oldPlaying )
 {
    UInt8 changed = getPlayingAnimations() ^ oldPlaying;           // 0x004525b5..0x004525bb
    if( !changed )                                                // 0x004525bd
       return;
 
+   UInt8 playing = false;
    for( Int32 i = 0; i < getCurrNumAnimations(); ++i )
    {
       const UInt8 wasChanged = ( ( 1 << i ) & changed ) != 0;
-      if( wasChanged == true )
+      if( wasChanged != true )
+         continue;
+      else
       {
-         const UInt8 playing = ( ( 1 << i ) & getPlayingAnimations() ) != 0;
+         playing = ( ( 1 << i ) & getPlayingAnimations() ) != 0;
          if( playing == true )
          {
             Part &part = m_parts[ i ];
             part.m_animationTime = manager->getCurrentTime();
          }
       }
    }
    setMaskBits( NetMaskPartFlags );                                          // 0x00452623..0x0045262a
... (13 more lines: git diff -W 901ef809f 6abbe5fc8 -- src/game/code/ssShapeObject.cpp)
```

## 54. `DynamicDataPlugin::readObjectFields` 0x005537c8 (src/game/code/FearDynamicDataPlugin.cpp, 488 bytes, was DIFF)

2026-12-03 00:05, merge 6abbe5fc8.
- readObjectFields matches with slot initialised to NULL; OPEN notes

```diff
@@ -650,86 +650,71 @@ void DynamicDataPlugin::writeObjectByName( FileWStream &stream, const char *name
 //@WRITTEN 0x0055378c DynamicDataPlugin::readObjectByName
 void DynamicDataPlugin::readObjectByName( FileRStream &stream, const char *name )
 {
    DataBlockManager::DataBlockBase *object = gCampaignDataBlocks.findDefinition( name );
    if( !object )
    {
       Console->printf( "Could not locate object: %s", name );
       return;
    }
    readObjectFields( stream, object, false );
 }
 
-// OPEN (pass 1, opus): 136/141 of 162 without the stand-in.  ssm alloc --solve: "text must rank below slot: it is 0.30
-// too heavy" (text 2.17, slot 1.88, the string arm weighs /7 in the switch): one halved mention of slot in an ownStrings
-// arm, or one fewer of text.  Tried (each alone; layout of 162): `if( !ownStrings ) { insert; delete } else *slot = text;`
-// 139; the same for the zero-length arm 136; both 134; `if( !length ) { zero } else { .. }` and `length == 0` 127; `else
-// if( ownStrings )` chains 141; `char *text` declared in each arm with slot declared at its init 135; `const char *s =
-// insert( .. ); delete [] text; *slot = s;` 149 at 488 bytes but by the jump table's alignment only (registers still
-// swapped, an extra store), not kept; `*slot = text = new char[1];` 135; `stream.read( length, text = new char[length] )`
-// 143 at 500 bytes; climb (readlocal..asgncond) 0 steps.  Left: the form that gives slot its extra use.
-// OPEN (pass 2, opus): colouring (model right in all 12): text 2.17 and slot 1.88 conflict, both con 1fc7 (call constraint, demand 3), so the order is by index and text takes EBX first; the original needs slot above text.  The original also copies the inline's result (ECX) into slot (`mov ebx,ecx`), ours computes it in slot's EDI: the inline's result is a temp of its own there.  Not compiled this pass.
-// OPEN (pass 3, opus): 136/162 (141).  --flow: same computation.  Tribes has no readObjectFields; its address form
-// `(const char **) ( DWORD( object ) + fieldTable[ i ].offset )` (and `(char *) object + ..`) for fieldAddress: the same code;
-// with a `Field &fld` reference 136/141 at 492 bytes.  Left as pass 2.
 //@WRITTEN 0x005537c8 DynamicDataPlugin::readObjectFields
 void DynamicDataPlugin::readObjectFields( StreamIO &stream,
                                           DataBlockManager::DataBlockBase *object,
                                           bool ownStrings )
 {
    DynamicDataBlockClass *recordClass = object->registeredClass;
    if( !recordClass ) return;
    object->definitionActive = ownStrings;
    Int32 rank = 0;
    for( ;; )
    {
       Int32 fieldIndex = 0;
       for( ; fieldIndex < recordClass->fieldTableSize; ++fieldIndex )
          if( recordClass->fieldTable[fieldIndex].ranking == rank ) break;
       if( fieldIndex == recordClass->fieldTableSize ) break;
       ++rank;
       switch( recordClass->fieldTable[fieldIndex].type )
       {
          case TypeString:
          case TypeCaseString:
          {
-            const char **slot;
+            const char **slot = NULL;
             char *text;
             Int32 length;
             stream.read( &length );
             slot = reinterpret_cast<const char **>( fieldAddress( object, recordClass, fieldIndex ) );
-            // OPEN (stand-in removed 2026-12-02): `(void) slot;` stood here and gave MATCH: a locator (one more counted use of slot), not source.  Its note: the shipped code mentions slot once more (ssm try); no code.  Without it the original's
-                                                               // `mov ebx,ecx` copy is missing: slot is copied from another value (a second local gives 144/162).
-                                                               // Ruled out: store orders, !ownStrings first, chained new, C-style casts, inline expanded.
             if( length )
             {
                text = new char[length];
                stream.read( length, text );
                if( ownStrings ) *slot = text;
                else
                {
                   *slot = stringTable.insert( text, false );
                   delete [] text;
                }
             }
             else
             {
                if( ownStrings )
                {
                   text = new char[1];
                   *slot = text;
                   text[0] = 0;
                }
                else *slot = stringTable.insert( "", false );
             }
             break;
          }
          case TypeInt: stream.read( 4, fieldAddress( object, recordClass, fieldIndex ) ); break;
          case TypeFloat: stream.read( 4, fieldAddress( object, recordClass, fieldIndex ) ); break;
          case TypeBool: stream.read( 1, fieldAddress( object, recordClass, fieldIndex ) ); break;
          case TypePoint3F: stream.read( 12, fieldAddress( object, recordClass, fieldIndex ) ); break;
          case TypeColorF: stream.read( 12, fieldAddress( object, recordClass, fieldIndex ) ); break;
       }
    }
 }
 
 //@WRITTEN 0x005539b0 DynamicDataPlugin::writeClassType
```

## 55. `StaticShape::applyDamageMaterialOverride` 0x00451ab8 (src/game/code/ssShapeObject.cpp, 118 bytes, was DIFF)

2026-12-02 23:42, merge 901ef809f.
- Merge: the setMaterial trio and WaitRoomDelegate::preRender match (member inlines)

```diff
@@ -508,120 +508,70 @@ void StaticShape::refreshStructureScriptHooks()
 //=================================================================================================
 // 0x00451a48  executeServerScriptCommand -- 112 bytes, __cdecl varargs
 //=================================================================================================
 //
 //     0x00451a57  mov eax,[edi+0x44] ; call 0x0058f1f8    ; SimManager::isServer
 //     0x00451a61  jne +0x1f ; else xor eax,eax ; ret      ; A CLIENT RUNS NOTHING
 //     0x00451a67  lea ebx,[ebp+0x14]                      ; &va_arg[0]
 //     0x00451a6a  mov eax,edi ; mov edx,[eax] ; call [edx+0x104]   ; the refresh, result DISCARDED
 //     0x00451a74  mov ecx,[ebp+0x10] ; mov eax,[ecx]      ; *fn
 //     0x00451a79  test eax,eax ; je -> return 0
 //     0x00451a81  mov [ebp-0x40],eax                      ; argv[0] = *fn
 //     0x00451a84  edx=1 ; eax=&[ebp-0x3c]                 ; &argv[1]
 //     0x00451a8c  while (argc > edx) { ebx+=4; *eax=[ebx-4]; edx++; eax+=4; }
 //     0x00451aa0  push 0 ; lea ecx,[ebp-0x40] ; edx=argc ; eax=ds:0x00712b34 ; call 0x005e3678
 //
 // THE COPY LOOP IS NOT DEAD.  `add esp,0xffffffc0` reserves 0x40 bytes at ebp-0x40; argv[0] is
 // written at ebp-0x40, the copy destination is ebp-0x3c, and ebp-0x40 is what execute is handed.
 // One sixteen-slot array, and `ebx` -- the caller's own vararg vector -- is the copy's SOURCE.
 // This is the same routine and the same trap as ssCallVehicleScript (0x00479c7c) in
 // fear/code/ssSpawnHooks.cpp; its comment has the long form.
 //
 // THE TRAILING ZERO IS privilegeLevel, AND THAT IS NOW SETTLED.  inc/ssSpawnHooks.h records it as
 // "NOT RECOVERED ... carried through this typedef rather than dropped".  The engine declares
 // `const char *execute(int argc, const char* argv[], int privelegeLevel = 0)` at inc/console.h:117,
 // a fourth parameter defaulting to the very value the shipped site pushes.  A header in the tree,
 // sharing no basis with the disassembly, names the argument.
 //
 // The shipped loop has no argc clamp; values above sixteen overrun the local argv array.
 // Its six callers use counts 2, 2, 2, 3, 3 and 4.
 const char *StaticShape::runStructureScript( Int32 argc, char **fn, ... )
 {
    // 0x00451a57.  The shipped code loads [obj+0x44] and calls isServer with no null test; a null
    // manager faults there. No null guard is present in the shipped body.
    if( !manager->isServer() )
       return 0;                                          // 0x00451a63
 
    va_list args;
    va_start( args, fn );                              // 0x00451a67, after server check
 
    // 0x00451a6e, `call [vtable+0x104]`. This is a native virtual member call; its result is
    // discarded at the shipped site too.
    //
    // IT RUNS BEFORE *fn IS READ, which is the whole reason the next line is not a use-after-free.
    refreshStructureScriptHooks();
 
    if( !*fn )
       return 0;                                          // 0x00451a7b
 
    const char *argv[ SSStructureScriptArgumentCapacity ];
    argv[ 0 ] = *fn;                                      // 0x00451a81
 
    for( int i = 1; i < argc; i++ )
       argv[ i ] = va_arg( args, const char * );          // 0x00451a93
    va_end( args );
 
    // 0x00451aac.  argc is passed UNCLAMPED, exactly as shipped; with argc > 16 the shipped code and
    // this one are both wrong, differently, and neither is reachable.
    return Console->execute( argc, argv, 0 );
 }
 
 // 0x00451ab8.  Replace this shape's part material (m_partIndex748) with damage-state material `material`.
 // Shipped order: no shape instance or a negative part index bails; the table initializes lazily.
-// OPEN: material/part in esi/edi swapped. ssm try: 18 forms (nested/early-return/split if x six bodies), 30 with a
-// lazy-init inline over the table, 6 with list passed last, a grid of const/register/int on both: none moves the
-// registers. Only an invented inline taking the list LAST (or an ESShapeInstance setter) gives the original order (26/41).
-// A `(void) material;` probe swaps them back (the original weighs `material` one use more), but the index and
-// table address then differ (6 body forms with the probe, best 26/41).
-// OPEN (pass 2, opus): 22/41 (26 layout); tried, each alone after `Int32 part = m_partIndex748;` and the lazy init:
-// `{ Int32 index = part; shapeInstance->damageMaterialList.setMaterial( index, g_ssDamageMaterials[ material ] ); }`
-// (best, 28/32: the original's &table[material] comes out right but the index is copied, `mov eax,edi`), the same with a
-// `const TS::Material &m` in the block (26/30), `list.getMaterial( part ) = source;` + hand flag test (25/30), a
-// `TS::Material *source`, `*( g_ssDamageMaterials + material )`, an `ESShapeInstance *inst` local (all 22/26); a lazy-init
-// inline `const TS::Material &ssDamageMaterial( Int32 )` as setMaterial's argument, with and without part/source locals
-// (at best 22/26). Every setMaterial caller in ssDamageCtor.cpp is DIFF too, except one written `{ Int32 material =
-// entry->material; ...setMaterial( material, ... ); }`: the inline (or a wrapper over it) is likely not the original's shape.
-// OPEN (pass 3, opus): 22/41, not reworked: measured with ESDamage's two setMaterial callers (ssDamageCtor.cpp, the pass 5
-// line there): `int part` / `const int part` (22), and in ts_material.h `fMaterials[index + fOffset]` and `(*this)[index] = mat`
-// (no change in either ESDamage caller).
-// OPEN (pass 4, opus): 22/41 (26 layout).  --flow: only the table's address differs (an unresolved-symbol artefact,
-// g_ssDamageMaterials is given a fake address): the same computation and control flow, so registers and schedule.  Tried
-// (grid, with const Int32/Int32/int part): the call with `g_ssDamageMaterials[ material ]` as the argument, through
-// `shapeInstance->damageMaterialList.` directly, a `TS::MaterialList &list` / `*list` local before the source: all 22;
-// --shapes --climb: nothing.
-// OPEN (pass 5, opus): 22/41 (26 layout).  0x007372a8 is one object: g_ssDamageMaterials[ 0 ] (4 TS::Materials of 0x4c;
-// ESDamage::destroyEntry addresses [ 3 ] at 0x0073738c, flags at +0x0c); the init flag is a separate byte at 0x006d8f88.
-// The bytes: material ESI, part EDI (read again after the test), after the init &table[material] into ESI (material dead),
-// list into EBX, then `add edi,fOffset` IN PLACE and `lea eax,[edi+edi*8]`.  Ours copies part into the inline's index
-// (`mov edx,esi`).  Tried: `{ Int32 index = part; ..setMaterial( index, g_ssDamageMaterials[ material ] ); }` (28/32, the
-// form drawOrForwardShapeNode matches with, but here a copy of a local: not kept; the index is still copied, `mov eax,edi`),
-// the call with the table element as argument and no locals (22), `Int32`/`int` part (22); in ts_material.h `index +=
-// fOffset; fMaterials[index] = mat;` (20; breaks drawOrForwardShapeNode).  All three setMaterial callers left share this.
-// OPEN (pass 6, opus): 22/41 (26 layout).  `alloc --scratch` (as ESDamage::destroyEntry): the inline's index is a copy of
-// part (one request more); the original adds fOffset into part's EDI in place.  Tried: `list[ part ] = source;` and
-// `list.getMaterial( part ) = source;` (19, still copied: not the inline's body), `int part` (22), in ts_material.h
-// `fMaterials[index + fOffset]` (22, reverted).  Left: what makes bcc32 fold the inline's index into the caller's dying local.
-// OPEN (pass 7, opus): colouring (model right in all 9 entries): ours has the inline's index as its own candidate (entry 5,
-// con 0x0044, conflicts list/<temp>/source) and it takes EDX.  The original's index is part's EDI; a separate temp that
-// conflicts with no call could only get EDI by conflicting with five coloured registers, so the original has NO separate
-// index candidate: the argument is substituted for the parameter.  Same in both ESDamage callers (ssDamageCtor.cpp).
-// What lets bcc32 substitute (the argument's type, a non-const local, the inline's form) is the open question.
-// OPEN (pass 8, opus): order: emission, as ESDamage::applyNodeMaterialOverride (-O-S: the same order).  In ESDamage::destroyEntry
-// a CSE temporary as the index argument (`setMaterial( entry->material, .. )` after a test that reads it) is substituted with no
-// copy: the substitution needs an argument the optimizer already holds; here `part` re-reads m_partIndex748 after the test
-// Tried: `list.setMaterial( m_partIndex748, source )` (15), the call through shapeInstance with the table element (25/29, a
-// locator: list and source left as dead locals).
 //@WRITTEN 0x00451ab8 StaticShape::applyDamageMaterialOverride
 void StaticShape::applyDamageMaterialOverride( Int32 material )
 {
    if( shapeInstance && m_partIndex748 >= 0 )                     // 0x00451ac7, 0x00451ad1
-   {
-      const Int32 part = m_partIndex748;                          // 0x00451ad3
-      if( !g_ssDamageMaterialsInitialized )                       // 0x00451ad9
-         ssInitDamageMaterials();
-      const TS::Material &source = g_ssDamageMaterials[ material ];   // 0x00451af5, taken before the dest address
-      TS::MaterialList &list = shapeInstance->damageMaterialList;     // 0x00451af0
-      list.setMaterial( part, source );                           // Darkstar's inline setMaterial, 0x00451b06..0x00451b26  // Darkstar's inline setMaterial, 0x00451b1b..0x00451b26
-   }
+      shapeInstance->setDamageMaterial( m_partIndex748, ssGetDamageMaterials()[ material ] );   // 0x00451ad3..0x00451b26
 }
... (2 more lines: git diff -W 71beaa0a2 901ef809f -- src/game/code/ssShapeObject.cpp)
```

## 56. `ESDamage::applyNodeMaterialOverride` 0x00464eb4 (src/game/code/ssDamageCtor.cpp, 91 bytes, was DIFF)

2026-12-02 23:42, merge 901ef809f.
- Merge: the setMaterial trio and WaitRoomDelegate::preRender match (member inlines)

```diff
@@ -1556,147 +1556,71 @@ SSEntryByteArray::~SSEntryByteArray()
 //---------------------------------------------------------------------------------------------
 // 0x00464e98 -- allocEntryArrayOfSize.  25 bytes.
 //
 //     mov [esi],bl                              ; the count, as a BYTE
 //     push eax ; call operator new[] ; pop ecx
 //     mov [esi+0x4],eax                         ; the POINTER
 //
 // GHIDRA'S COMMENT ON THIS ONE IS WRONG AND THE MISTAKE IS INSTRUCTIVE: it says the allocation's
 // result is discarded and the size is "recorded again at +0x04".  The store at 0x00464eab is
 // `mov [esi+0x4],eax` with eax straight out of operator new[] -- it is the POINTER.  The
 // decompiler lost it because it modelled operator new[] as returning nothing.
 //
 // AND IT IS DEAD IN THE SHIPPED GAME.
 //
 // So it is transcribed for completeness and it is not on any live path.  What it allocates, read
 // from that dead caller, is one BYTE PER ENTRY PLUS ONE PER ARMOR RECORD -- `edx = [ebp+0x28] +
 // [ebp+0xb4]`, the table's entry count plus its armorRecords -- which the caller then fills with
 // (curHits / maxHits * 255) per entry.
 //
 //@WRITTEN 0x00464e98 SSEntryByteArray::alloc
 void SSEntryByteArray::alloc( Int32 n )
 {
    const UInt8 c = (UInt8) n;
    count = c;
    bytes = new UInt8[ c ];
 }
 
 // 0x00464eb4, the derived ESDamage vtable's +4 slot.  This helper is reached from the matching
 // derived Damage path in Damage::linkShapeNode; the base Damage slot is a separate one-byte RET.
-// OPEN (pass 9, opus): order: 0x00464ed9..0x00464ef5: emission (`#pragma option -O-S` gives the same `mov eax,edx; mov edx,A`
-// before the index sum).  Rule 1 read on the inline's arguments: ours binds `mat` (key 0) before the index copy; the original
-// has no index copy and loads `&mat` at the call, i.e. its index argument is substituted (destroyEntry: a CSE temporary does
-// that, see its pass 6 line); here material is read once, so no CSE; not tried further.
 //@WRITTEN 0x00464eb4 ESDamage::applyNodeMaterialOverride
-// OPEN: original evaluates the const-ref argument g_ssDamageMaterials[0] last (mov edx,<global> just before the TS::Material::operator= call, after the index multiply); ours loads it first. Tried: no material local, list reference local, *g_ssDamageMaterials: all worse (14 of 31).
-// OPEN (pass 2, fable): unchanged, 22/31 (24 layout), 95 bytes against 91.  The original adds fOffset to the index in the register
-// the material was read into (`mov edx,[entry+0x30]` .. `add edx,eax`) and loads the material's address last; ours copies the local
-// into the inline's index (`mov eax,edx`) and takes edx for the address at once.  Tried: `setMaterial( entry->material, .. )` with
-// the instance local (16), with no instance local (14), `(int) entry->material` (16), `int material` (22), a `TS::MaterialList
-// *list` local with Int32 / int material (22), a `TS::MaterialList &` on the cast expression (14), a `TS::Material &black` local
-// (23, 96 bytes), `*g_ssDamageMaterials` (22), `entry = 0;` after the read (22).
-// OPEN (pass 3, fable): unchanged, 22/31.  `ssm live`: EBX entry, ESI this, EAX instance, EDX material; the inline's `index` and
-// `mat` temporaries are not listed (the listing stops at the call statement), the code shows them: index EAX (`mov eax,edx`), mat
-// EDX at the inline's entry.  The original: index stays in EDX (material and index are one), mat has no register and is loaded
-// just before the call.  ESDamage::destroyEntry below (17/32, the same inline) is the same thing seen from the other side: the
-// original has material EDX, instance EAX; ours material EAX, instance EDX, mat EDX early.  So in both the inline's `mat`
-// (arrival register EDX for the operator= call, two uses) outranks the index in ours and not in the original.  Tried here:
-// setMaterial's body as `getMaterial( index ) = mat;` in ts_material.h (the same code in both functions); in destroyEntry: a
-// named `Int32 material` / `int material` read before the test and passed on (13, material still EAX and this/entry swapped),
-// read but not passed (16), `if( !instance )` (17).  Untested: an inline whose `mat` is used once (the flag test on another
-// expression), which is what the model asks for.
-// OPEN (pass 4, opus): unchanged, 22/31.  `ssm live --against`: entry EBX, this ESI, instance EAX agree; the difference is
-// inside the setMaterial statement: the inline's `index` is a copy of material (ours `mov eax,edx`, the sum built in EAX), the
-// original adds fOffset into material's own EDX and loads `&mat` into EDX only at the call.  The model has no count for an
-// inline's parameter copy, so it says nothing here.  Tried (each alone): the material local and the call in their own `{ }`
-// block (the form drawOrForwardShapeNode matches with), the block after the instance line, a `TS::MaterialList &list` local:
-// all the same code (22/31).  destroyEntry below reached the original's material/instance registers with `if( instance )`
-// round the call; the same index copy is what is left there.
-// OPEN (pass 5, opus): 22/31.  StaticShape::applyDamageMaterialOverride (ssShapeObject.cpp 0x00451ab8, DIFF) has the same
-// difference: there too the original adds fOffset into the caller's own index register (`add edi,edx`, part in EDI) and ours
-// copies the index into the inline's parameter first (`mov edx,esi`).  So it is the setMaterial inline (or its call form)
-// in all three, not this body.  Tried in ts_material.h, measured on this function and destroyEntry and reverted:
-// `fMaterials[index + fOffset] = mat;` and `(*this)[index] = mat;` (both unchanged, 22 and 19); in StaticShape: `int part`,
-// `const int part`, the list reached through shapeInstance (all 22).
-// OPEN (pass 6, opus): 22/31.  The bytes: index sum in material's EDX, product to EAX by `lea eax,[edx+edx*8]` (no copy),
-// fMaterials then into EDX, `add eax,edx`, `&mat` into EDX at the call.  Ours copies material to EAX and loads `&mat` into
-// EDX before the index.  Tried, each alone: no material local (16), the whole as one call through the cast (14), the block
-// `{ Int32 material = ..; setMaterial( material, .. ); }` (22, same code), a `TS::MaterialList &list` on the cast (14), a
-// lazy-init inline `const TS::Material &ssDamageMaterial( int i )` in ssDamageMaterials.h as the argument, as a `mat` local,
-// as a statement (16..18).  `ssm alloc --solve`: not solved by any priority change (60 compiles): a shape, not a weight.
-// OPEN (pass 7, opus): 22/31; see destroyEntry's pass 4 line (the inline's index copy is the one request more).
-// OPEN (pass 8, opus): colouring: the inline's index temp (con 0x44, entry 5) conflicts only with the list (EBX) and takes EAX; material EDX.  The original's index shares material's EDX, which the model gives only if the index temp conflicts with instance (EAX), i.e. the original binds the index while instance is still live (before &instance->damageMaterialList).  Not found a source form for that; destroyEntry pass 5 tried setMaterial( entry->material, .. ) (19).
 void ESDamage::applyNodeMaterialOverride( Damage::Component *entry )   // ESDamage vtable +0x04
 {
    if( entry->pairIndex == -1 )
       return;                                                   // 0x00464eba..0x00464ebe
 
    if( !g_ssDamageMaterialsInitialized )
       ssInitDamageMaterials();                                   // 0x00464ec0..0x00464eca
 
    ESShapeInstance *instance = (ESShapeInstance *) slotVec[ entry->pairIndex ].object;   // 0x00464ecf..0x00464ed5
-   Int32 material = entry->material;
-   instance->damageMaterialList.setMaterial( material, g_ssDamageMaterials[ 0 ] );   // 0x00464ed9..0x00464f08
+   instance->setDamageMaterial( entry->material, g_ssDamageMaterials[ 0 ] );   // 0x00464ed9..0x00464f08
 }
 
 //---------------------------------------------------------------------------------------------
 // Damage vtable 0x006cd0d4 slot +0x14 -- 0x00464f10 "drawNodeWithMaterialOverride", 90 real bytes.
 // The base destroy runs, then the selected entry in the paired ESShapeInstance's +0x168 material
 // list receives the black material payload.
 //
 //     0x00464f1a  call 0x00463a74 (the base, above) -- WRITTEN
 //     0x00464f1f  entry +0x30 == -1 -> return
 //     0x00464f27  obj = [ [damage+0x14] + entry+0x28 * 8 + 4 ]  (the pair vector, 8-byte elements)
 //     0x00464f31  obj == 0 -> return
 //     0x00464f35  list = obj + 0x168 ; dst = [list+0x1c] + ( entry+0x30 + [list+0x08] ) * 0x4c
 //     0x00464f55  TS::Material::copyFrom( dst, ds:0x0073738c ) -- the BLACK damage material
 //     0x00464f5a  if( ds:0x00737398 & 2 )  [list+0x2c] = 0
 // 0x0061b96c copies 16 dwords from Material+0x0c (the typed 64-byte Params); the tree's existing
 // MaterialList and Material types now carry that same list and payload layout.
 //---------------------------------------------------------------------------------------------
-// OPEN (pass 1, opus): 19/32 (22 layout; was 17/17).  `ssm live --against` before: @temp5 (entry->material, shared by
-// the test and the call) EAX against the original's EDX, instance EDX against EAX.  `if( instance ) setMaterial(..)` in
-// place of `if( instance == 0 ) return;` gives both the original's registers (also `if( entry->material != -1 ) { ..
-// if( instance ) .. }`, the same code).  Left: the inline's index is copied (`mov eax,edx`, the address built in EAX then
-// `mov eax,edx` back) where the original adds fOffset into EDX itself, and the list base takes ESI where the original
-// reuses EBX.  Tried: a named `Int32 material` read after the base call and passed on with `if( instance )` (11; alone, with the
-// early returns: instance outranks it and takes EDX, material EAX),
-// a `TS::MaterialList &list` local (17), one `if( entry->material == -1 || !slotVec[..].object ) return;` (14); --probe:
-// no hit.
-// OPEN (pass 2, opus): 19/32, see applyNodeMaterialOverride's pass 5 line: the three setMaterial callers share the index copy.
-// OPEN (pass 3, opus): 22/32 (25 layout), `--flow`: same computation.  `{ Int32 material = entry->material; ..setMaterial(
-// material, .. ); }` inside `if( instance )` (the form drawOrForwardShapeNode MATCHes with) gives the list in EBX as the original.
-// Left: the original builds the address with fMaterials in EAX and the index sum in EDX (`add eax,edx`, no final move) where
-// ours (and the matched drawOrForwardShapeNode's original) sums in EAX, adds into EDX and moves back.  Tried: the field as `int`
-// (unchanged), `TS::MaterialList &list` local (22), the early return with the block (18), --shapes --climb (nothing).
-// OPEN (pass 4, opus): 22/32 (25 layout).  `alloc --scratch`: request #7 is the inline's `index` copied out of material's
-// EDX (`mov eax,edx`), a request the original lacks (its index is material's register itself, so fMaterials takes EAX).
-// Tried: `int material` (22), `Int32 material; material = ..;` (22), `getMaterial( material ) = ..` (19); in ts_material.h
... (30 more lines: git diff -W 71beaa0a2 901ef809f -- src/game/code/ssDamageCtor.cpp)
```

## 57. `ESDamage::destroyEntry` 0x00464f10 (src/game/code/ssDamageCtor.cpp, 90 bytes, was DIFF)

2026-12-02 23:42, merge 901ef809f.
- Merge: the setMaterial trio and WaitRoomDelegate::preRender match (member inlines)

```diff
@@ -1556,147 +1556,71 @@ SSEntryByteArray::~SSEntryByteArray()
 //---------------------------------------------------------------------------------------------
 // 0x00464e98 -- allocEntryArrayOfSize.  25 bytes.
 //
 //     mov [esi],bl                              ; the count, as a BYTE
 //     push eax ; call operator new[] ; pop ecx
 //     mov [esi+0x4],eax                         ; the POINTER
 //
 // GHIDRA'S COMMENT ON THIS ONE IS WRONG AND THE MISTAKE IS INSTRUCTIVE: it says the allocation's
 // result is discarded and the size is "recorded again at +0x04".  The store at 0x00464eab is
 // `mov [esi+0x4],eax` with eax straight out of operator new[] -- it is the POINTER.  The
 // decompiler lost it because it modelled operator new[] as returning nothing.
 //
 // AND IT IS DEAD IN THE SHIPPED GAME.
 //
 // So it is transcribed for completeness and it is not on any live path.  What it allocates, read
 // from that dead caller, is one BYTE PER ENTRY PLUS ONE PER ARMOR RECORD -- `edx = [ebp+0x28] +
 // [ebp+0xb4]`, the table's entry count plus its armorRecords -- which the caller then fills with
 // (curHits / maxHits * 255) per entry.
 //
 //@WRITTEN 0x00464e98 SSEntryByteArray::alloc
 void SSEntryByteArray::alloc( Int32 n )
 {
    const UInt8 c = (UInt8) n;
    count = c;
    bytes = new UInt8[ c ];
 }
 
 // 0x00464eb4, the derived ESDamage vtable's +4 slot.  This helper is reached from the matching
 // derived Damage path in Damage::linkShapeNode; the base Damage slot is a separate one-byte RET.
-// OPEN (pass 9, opus): order: 0x00464ed9..0x00464ef5: emission (`#pragma option -O-S` gives the same `mov eax,edx; mov edx,A`
-// before the index sum).  Rule 1 read on the inline's arguments: ours binds `mat` (key 0) before the index copy; the original
-// has no index copy and loads `&mat` at the call, i.e. its index argument is substituted (destroyEntry: a CSE temporary does
-// that, see its pass 6 line); here material is read once, so no CSE; not tried further.
 //@WRITTEN 0x00464eb4 ESDamage::applyNodeMaterialOverride
-// OPEN: original evaluates the const-ref argument g_ssDamageMaterials[0] last (mov edx,<global> just before the TS::Material::operator= call, after the index multiply); ours loads it first. Tried: no material local, list reference local, *g_ssDamageMaterials: all worse (14 of 31).
-// OPEN (pass 2, fable): unchanged, 22/31 (24 layout), 95 bytes against 91.  The original adds fOffset to the index in the register
-// the material was read into (`mov edx,[entry+0x30]` .. `add edx,eax`) and loads the material's address last; ours copies the local
-// into the inline's index (`mov eax,edx`) and takes edx for the address at once.  Tried: `setMaterial( entry->material, .. )` with
-// the instance local (16), with no instance local (14), `(int) entry->material` (16), `int material` (22), a `TS::MaterialList
-// *list` local with Int32 / int material (22), a `TS::MaterialList &` on the cast expression (14), a `TS::Material &black` local
-// (23, 96 bytes), `*g_ssDamageMaterials` (22), `entry = 0;` after the read (22).
-// OPEN (pass 3, fable): unchanged, 22/31.  `ssm live`: EBX entry, ESI this, EAX instance, EDX material; the inline's `index` and
-// `mat` temporaries are not listed (the listing stops at the call statement), the code shows them: index EAX (`mov eax,edx`), mat
-// EDX at the inline's entry.  The original: index stays in EDX (material and index are one), mat has no register and is loaded
-// just before the call.  ESDamage::destroyEntry below (17/32, the same inline) is the same thing seen from the other side: the
-// original has material EDX, instance EAX; ours material EAX, instance EDX, mat EDX early.  So in both the inline's `mat`
-// (arrival register EDX for the operator= call, two uses) outranks the index in ours and not in the original.  Tried here:
-// setMaterial's body as `getMaterial( index ) = mat;` in ts_material.h (the same code in both functions); in destroyEntry: a
-// named `Int32 material` / `int material` read before the test and passed on (13, material still EAX and this/entry swapped),
-// read but not passed (16), `if( !instance )` (17).  Untested: an inline whose `mat` is used once (the flag test on another
-// expression), which is what the model asks for.
-// OPEN (pass 4, opus): unchanged, 22/31.  `ssm live --against`: entry EBX, this ESI, instance EAX agree; the difference is
-// inside the setMaterial statement: the inline's `index` is a copy of material (ours `mov eax,edx`, the sum built in EAX), the
-// original adds fOffset into material's own EDX and loads `&mat` into EDX only at the call.  The model has no count for an
-// inline's parameter copy, so it says nothing here.  Tried (each alone): the material local and the call in their own `{ }`
-// block (the form drawOrForwardShapeNode matches with), the block after the instance line, a `TS::MaterialList &list` local:
-// all the same code (22/31).  destroyEntry below reached the original's material/instance registers with `if( instance )`
-// round the call; the same index copy is what is left there.
-// OPEN (pass 5, opus): 22/31.  StaticShape::applyDamageMaterialOverride (ssShapeObject.cpp 0x00451ab8, DIFF) has the same
-// difference: there too the original adds fOffset into the caller's own index register (`add edi,edx`, part in EDI) and ours
-// copies the index into the inline's parameter first (`mov edx,esi`).  So it is the setMaterial inline (or its call form)
-// in all three, not this body.  Tried in ts_material.h, measured on this function and destroyEntry and reverted:
-// `fMaterials[index + fOffset] = mat;` and `(*this)[index] = mat;` (both unchanged, 22 and 19); in StaticShape: `int part`,
-// `const int part`, the list reached through shapeInstance (all 22).
-// OPEN (pass 6, opus): 22/31.  The bytes: index sum in material's EDX, product to EAX by `lea eax,[edx+edx*8]` (no copy),
-// fMaterials then into EDX, `add eax,edx`, `&mat` into EDX at the call.  Ours copies material to EAX and loads `&mat` into
-// EDX before the index.  Tried, each alone: no material local (16), the whole as one call through the cast (14), the block
-// `{ Int32 material = ..; setMaterial( material, .. ); }` (22, same code), a `TS::MaterialList &list` on the cast (14), a
-// lazy-init inline `const TS::Material &ssDamageMaterial( int i )` in ssDamageMaterials.h as the argument, as a `mat` local,
-// as a statement (16..18).  `ssm alloc --solve`: not solved by any priority change (60 compiles): a shape, not a weight.
-// OPEN (pass 7, opus): 22/31; see destroyEntry's pass 4 line (the inline's index copy is the one request more).
-// OPEN (pass 8, opus): colouring: the inline's index temp (con 0x44, entry 5) conflicts only with the list (EBX) and takes EAX; material EDX.  The original's index shares material's EDX, which the model gives only if the index temp conflicts with instance (EAX), i.e. the original binds the index while instance is still live (before &instance->damageMaterialList).  Not found a source form for that; destroyEntry pass 5 tried setMaterial( entry->material, .. ) (19).
 void ESDamage::applyNodeMaterialOverride( Damage::Component *entry )   // ESDamage vtable +0x04
 {
    if( entry->pairIndex == -1 )
       return;                                                   // 0x00464eba..0x00464ebe
 
    if( !g_ssDamageMaterialsInitialized )
       ssInitDamageMaterials();                                   // 0x00464ec0..0x00464eca
 
    ESShapeInstance *instance = (ESShapeInstance *) slotVec[ entry->pairIndex ].object;   // 0x00464ecf..0x00464ed5
-   Int32 material = entry->material;
-   instance->damageMaterialList.setMaterial( material, g_ssDamageMaterials[ 0 ] );   // 0x00464ed9..0x00464f08
+   instance->setDamageMaterial( entry->material, g_ssDamageMaterials[ 0 ] );   // 0x00464ed9..0x00464f08
 }
 
 //---------------------------------------------------------------------------------------------
 // Damage vtable 0x006cd0d4 slot +0x14 -- 0x00464f10 "drawNodeWithMaterialOverride", 90 real bytes.
 // The base destroy runs, then the selected entry in the paired ESShapeInstance's +0x168 material
 // list receives the black material payload.
 //
 //     0x00464f1a  call 0x00463a74 (the base, above) -- WRITTEN
 //     0x00464f1f  entry +0x30 == -1 -> return
 //     0x00464f27  obj = [ [damage+0x14] + entry+0x28 * 8 + 4 ]  (the pair vector, 8-byte elements)
 //     0x00464f31  obj == 0 -> return
 //     0x00464f35  list = obj + 0x168 ; dst = [list+0x1c] + ( entry+0x30 + [list+0x08] ) * 0x4c
 //     0x00464f55  TS::Material::copyFrom( dst, ds:0x0073738c ) -- the BLACK damage material
 //     0x00464f5a  if( ds:0x00737398 & 2 )  [list+0x2c] = 0
 // 0x0061b96c copies 16 dwords from Material+0x0c (the typed 64-byte Params); the tree's existing
 // MaterialList and Material types now carry that same list and payload layout.
 //---------------------------------------------------------------------------------------------
-// OPEN (pass 1, opus): 19/32 (22 layout; was 17/17).  `ssm live --against` before: @temp5 (entry->material, shared by
-// the test and the call) EAX against the original's EDX, instance EDX against EAX.  `if( instance ) setMaterial(..)` in
-// place of `if( instance == 0 ) return;` gives both the original's registers (also `if( entry->material != -1 ) { ..
-// if( instance ) .. }`, the same code).  Left: the inline's index is copied (`mov eax,edx`, the address built in EAX then
-// `mov eax,edx` back) where the original adds fOffset into EDX itself, and the list base takes ESI where the original
-// reuses EBX.  Tried: a named `Int32 material` read after the base call and passed on with `if( instance )` (11; alone, with the
-// early returns: instance outranks it and takes EDX, material EAX),
-// a `TS::MaterialList &list` local (17), one `if( entry->material == -1 || !slotVec[..].object ) return;` (14); --probe:
-// no hit.
-// OPEN (pass 2, opus): 19/32, see applyNodeMaterialOverride's pass 5 line: the three setMaterial callers share the index copy.
-// OPEN (pass 3, opus): 22/32 (25 layout), `--flow`: same computation.  `{ Int32 material = entry->material; ..setMaterial(
-// material, .. ); }` inside `if( instance )` (the form drawOrForwardShapeNode MATCHes with) gives the list in EBX as the original.
-// Left: the original builds the address with fMaterials in EAX and the index sum in EDX (`add eax,edx`, no final move) where
-// ours (and the matched drawOrForwardShapeNode's original) sums in EAX, adds into EDX and moves back.  Tried: the field as `int`
-// (unchanged), `TS::MaterialList &list` local (22), the early return with the block (18), --shapes --climb (nothing).
-// OPEN (pass 4, opus): 22/32 (25 layout).  `alloc --scratch`: request #7 is the inline's `index` copied out of material's
-// EDX (`mov eax,edx`), a request the original lacks (its index is material's register itself, so fMaterials takes EAX).
-// Tried: `int material` (22), `Int32 material; material = ..;` (22), `getMaterial( material ) = ..` (19); in ts_material.h
... (30 more lines: git diff -W 71beaa0a2 901ef809f -- src/game/code/ssDamageCtor.cpp)
```

## 58. `SimGui::WaitRoomDelegate::preRender` 0x0053ee08 (src/game/code/ssWaitRoomDelegate.cpp, 316 bytes, was DIFF)

2026-12-02 23:42, merge 901ef809f.
- WaitRoomDelegate::preRender reads the name field's flag through takeChanged()

```diff
@@ -340,119 +340,99 @@ Int32 WaitRoomDelegate::findFirstVisibleControlTag()
 // 0x0053ec6c, 412 B.  The seven controls are told whether they are the one named by tag; the panels are sized for the chat or the vehicle
 // screen; the game-info tab clears its panel flag and the PlayerManager's shell latch; the chat window follows its holder's size.
 //@WRITTEN 0x0053ec6c SimGui::WaitRoomDelegate::focusFirstMatchingControl
 void WaitRoomDelegate::focusFirstMatchingControl( Int32 tag )
 {
    static const Int32 controlTags[ 7 ] =
       { IDVCZ_CONTROLLER, IDPIC_CONTROLLER, IDCSD_CONTROLLER, IDSIC_CONTROLLER, IDADM_CONTROLLER, IDSCB_CONTROLLER, IDGIH_CONTROLLER };
 
    Control *content = m_canvas->getContentControl();
    for( int i = 0; i < 7; i++ )
    {
       Control *c = content->findControlWithTag( controlTags[ i ] );
       if( c )
          c->setVisible( tag == controlTags[ i ] );
    }
 
    Control *panel  = content->findControlWithTag( TagResizedPanel );
    Control *holder = content->findControlWithTag( TagChatWindow );
    if( tag == IDCSD_CONTROLLER )
    {
       panel->extent.y = 0xd6;
       holder->position.y = 0xdf;
       holder->extent.y = 0xd7;
       Control *edit = content->findControlWithTag( TagNameButton );
       m_canvas->makeFirstResponder( edit );
    }
    else
    {
       panel->extent.y = 0x152;
       holder->position.y = 0x15b;
       holder->extent.y = 0x5b;
    }
 
    if( tag == IDGIH_CONTROLLER )
    {
       GuiTabCtrl *tab = dynamic_cast<GuiTabCtrl *>( content->findControlWithTag( TagGameInfoTab ) );
       tab->setPanelFlagAndStamp( false );
       PlayerManager::get( manager )->shellLatch = false;
    }
 
    if( m_chatReceive )
    {
       Point2I *size = &m_chatReceive->extent;
       size->set( holder->extent.x - 16, holder->extent.y - 24 );
       m_chatReceive->resize( m_chatReceive->position, m_chatReceive->extent );
    }
 
    content->setUpdate();
 }
 
 // 0x0053ee08, 316 B, Delegate::preRender (slot +0x24: the content control is about to be rendered).  Once the game is ended the END GAME
 // message is sent again; once the server view is wanted the wait room is left; otherwise the screen is refreshed and what the player
 // changed since the last frame is sent: a vehicle picked in the depot list (its bytes are published and freed), the name, squad or team
 // fields (the identity).  Each control's changed flag is cleared as it is read.
-// OPEN (pass 2, Opus): unchanged; tried (alone): `(Int32) identity.team`, `(UInt32)`, `(int)`, `&identity.name[0], &identity.squad[0]`: no change.
-// OPEN: 102 of 107; one register: the shipped zero-extension of the team byte goes through ECX (xor ecx,ecx / mov cl / push ecx), ours EAX.  Tried: --probe (no hit), a PlayerManager local, a team local; PlayerManager::sendPlayerInfo takes Int32 team to get the xor/mov at all.
-// OPEN (pass 3, opus): unchanged, 104/107.  `ssm live --against`: no occupant differs; the pushed team argument's
-// temporary is ECX in the original, EAX in ours (a statement temporary, outside the model).  Tried (each alone): a
-// `PlayerManager *pm` local for the get, an `Int32 team = identity.team;` local, `if( changed == true )`, `if( !changed )
-// return;` before the identity block: none better.
-// OPEN (pass 4, opus): 104/107.  Read from the bytes first: the same branches, calls, read-then-clear flags, delete [] and the two
-// dynamic_cast gets as ours; only the team byte's temporary differs (ECX: the next in the rotation after fillIdentity's `lea edx`;
-// ours restarts at EAX).  Tried (grid, both blocks): `UInt8 changed`, `const bool changed` for either flag: no change.
-// OPEN (pass 5, opus): 104/107; --scratch: request #28 (the team byte's zero-extension, ours EAX, the original ECX): "the
-// original made one request more since the restart at `lea edx,[esp+0x8]`": between fillIdentity's address argument and the
-// team push the original asks once more (EAX) with no instruction of its own to show for it (fillIdentity's `this` is
-// already in EAX on both sides).  No form found; not retried beyond pass 3's and 4's.
-// OPEN (pass 6, opus): colouring: every named candidate has the original's register (alloc --against); the zero-extended byte argument goes through EAX, the original's ECX (a scratch round): not colouring.
-// OPEN (pass 7, opus): scratch, not order: no instruction moves.  Rule 1 read on the two calls: sendPlayerInfo's team is its
-// stack argument (pushed during the walk, before the get inline), so its zero-extension is the first request after
-// fillIdentity( &identity ); the original's one request more (EAX) fits fillIdentity's `this` being of key 0x40 there and
-// requested although already in EAX (a CSE temporary, a reference local); ours is the plain local nameField.  Not tried.
 //@WRITTEN 0x0053ee08 SimGui::WaitRoomDelegate::preRender
 void WaitRoomDelegate::preRender()
 {
    if( m_confirmed )                                                  // 0x0053ee11
    {
       onMessage( 0, MsgEndGame );                                     // 0x0053ee1a..0x0053ee23  slot +0x80
    }
    else if( m_serverView )                                            // 0x0053ee2e
       focusServerView();                                              // 0x0053ee37
    else
    {
       toggleStaticsGhosted();                                         // 0x0053ee43
       Control *content = m_canvas->getContentControl();               // 0x0053ee48
       GuiVehCustController *list = static_cast<GuiVehCustController *>( content->findControlWithTag( TagVehicleList ) );   // 0x0053ee52
       if( list )
       {
          bool changed = list->m_1d4;                                  // 0x0053ee62
          list->m_1d4 = false;                                         // 0x0053ee68
          if( changed )
          {
             UInt8 *data;                                              // esp
             Int32 length;                                             // esp+4
             list->serializeSelectedVehicle( &data, &length );         // 0x0053ee79
             if( length )                                              // 0x0053ee7e
             {
                PlayerManager::get( manager )->postPlayerSelectVehicleEventFromDepot( data, length );   // 0x0053ee86..0x0053eebe
                delete [] data;                                        // 0x0053eec7
             }
          }
       }
 
       GuiPlayerInfoController *nameField = static_cast<GuiPlayerInfoController *>( content->findControlWithTag( TagNameField ) );   // 0x0053eecd
       if( nameField )
       {
-         bool changed = nameField->m_1ac;                             // 0x0053eedd
-         nameField->m_1ac = false;                                    // 0x0053eee3
-         if( changed )
+         if( nameField->takeChanged() )                               // 0x0053eedd..0x0053eeec
          {
             GuiPlayerInfoController::Identity identity;
             nameField->fillIdentity( &identity );                     // 0x0053eef2
             PlayerManager::get( manager )->sendPlayerInfo( identity.name, identity.squad, identity.team );   // 0x0053ef01..0x0053ef37
          }
       }
    }
 }
 
... (1 more lines: git diff -W 71beaa0a2 901ef809f -- src/game/code/ssWaitRoomDelegate.cpp)
```

## 59. `Vehicle::updateArtilleryState` 0x0046c0c0 (src/game/code/ssVehicleModule.cpp, 2376 bytes, was DIFF)

2026-12-02 22:04, merge 71beaa0a2.
- Vehicle::updateArtilleryState: name the server manager and case 7's, MATCH

```diff
@@ -2971,459 +2971,419 @@ void Vehicle::onDeleteNotify( SimObject *object )
 //---------------------------------------------------------------------------------------------
 // B2 -- 0x0046be20, Vehicle::processEvent.  671 bytes, WHOLE.
 //
 // TWO DISPATCH STRUCTURES, and the second is a jump table INSIDE the body.  0x0046beab..0x0046bf0e
 // is 25 dwords covering event types 0x453..0x46b, and objdump renders it as `rol`, `inc esi` and
 // `add BYTE PTR [esi+0x0]`. It was read as dwords, not disassembled. SIXTEEN of the 25 entries are
 // the default arm, which is why the table exists at all.
 //
 // It is declared and called, NOT transcribed -- it is the other caller of 0x004adcbc, the
 // function ssSelection.cpp deliberately does not model, and pulling it in here would model it by
 // the back door.
 //---------------------------------------------------------------------------------------------
 //@WRITTEN 0x0046be20 Vehicle::processEvent
 bool Vehicle::processEvent( const SimEvent *event )
 {
    switch( event->type )
       {
       case SS_EV_IN_GAME_COMMAND:  return ssHandleInGameCommand( this, (const SimActionEvent *) event );              // 0x0046bf0f, INHERITED
 
       case SS_EV_WEAPON_CHARGE:  return updateWeaponChargeAndMounts( (SSVehicleTickEvent *) event );      // 0x0046bf1d, INHERITED
 
       case SS_EV_DAMAGE_CHANGED:  return ssVehicleDamageChanged( this, (DamageChangedEvent *) event );   // 0x0046bf2b, INHERITED
 
       case SS_EV_TRIGGER_VOLUME:
          return ssCheckTriggerVolumes( this, (SSTriggerVolumeEvent *) event );                    // 0x0046bf39, INHERITED
 
       case SS_EV_TASK_COMMAND:  return ssApplyTaskCommandToController( this, (SSVehicleTickEvent *) event );     // 0x0046bf47
 
       case SS_EV_DETACH_AND_DELETE:  return ssNotifyDetachAndDeleteObject( this, (SSObjectEvent *) event );      // 0x0046bf55
 
       case LocalNavigationTimedOutEventType:  return ssNotifyThenDeleteAttachedObject( this, (SSVehicleTickEvent *) event );   // 0x0046bf63
 
       case ESDestroyEventType:  return ssPullOff( this, (ESDestroyEvent *) event );                          // 0x0046bf71
 
       case ESRegenEventType:  return ssDetachAllParts( this, (ESRegenEvent *) event );                   // 0x0046bf7f
 
       case SS_EV_ARTILLERY:  return updateArtilleryState( (SSVehicleTickEvent *) event );             // 0x0046bf8d, INHERITED
 
       case IssueOrderEventType:  return ssHandleObjectEventWithChatter( this, (SSObjectEvent *) event );     // 0x0046bf9b
 
       case SS_EV_RUN_TRIGGER:  return ssRunTriggerForEventSource( this, (SSTriggerSourceEvent *) event );         // 0x0046bfa9
 
       case SS_EV_SET_CONTROL_OBJECT:                                                     // 0x0046bfb7
          {
          SimGui::TSControl *o = (SimGui::TSControl *) this->getManager()->findObject( HudManagerId );
          o->setObject( this, 0 );                                        // SimGui::TSControl::setObject 0x005d5fc4
          break;
          }
 
       case SS_EV_POP_ACTION_MAP:                                                     // 0x0046bfd2
          popObjectActionMap();
          break;                                                       // return DISCARDED
 
       case SS_EV_ENTER_VEHICLE:                                                      // 0x0046bfde
          {
          this->loadControlActionMap();                                                // vehicle vtable +0x108
 
          // 0x0046bfe8..0x0046bff5: the singleton, literal "Camera", and objectName at +0x04.
          Console->setVariable( "Camera", this->getName() );
 
          if( !this->inDemoPlayback )
             // 0x0046c008.  The static setter called through the instance (`call ebx`).
             SimGui::HudManager::get()->setViewportFlags( false, false );   // 0x0046c008..0x0046c016
          break;
          }
 
       case SimEditEventType:                                                      // 0x0046c01d
          {
          const SimEditEvent *editEvent = (const SimEditEvent *) event;
          if( editEvent->editorId == 0x1f )
          {
             // ONE BYTE OF THE EVENT INTO TWO GLOBALS.  The two stores are consecutive and take the
             // same DL, so the two globals are kept in step by this arm and by nothing else here.
             gSSEditEventState = editEvent->state;
             gSSEditEventStateCopy = gSSEditEventState;
          }
          break;
          }
 
       case NavMarkerEventType:                                                      // 0x0046c03c
          {
          const ESNavMarkerEvent *navEvent = (const ESNavMarkerEvent *) event;
          if( navEvent->marker )
          {
             navEvent->marker->setDisplayable( navEvent->flag );                    // ESNavMarker::setDisplayable 0x0048de2c
             esRefreshOrderTarget( this, navEvent->marker->markerId ); // 0x0046a6c4; reload after callback
          }
          break;
          }
 
       case SS_EV_SET_TRANSFORM:                                                      // 0x0046c05d
          {
          // The event carries a TMat3F at +0x20; it is passed BY VALUE (the caller reserves 0x34
          // bytes and does not reclaim them, so setTransformChecked cleans 52).
          this->setPosition( ( (SSHEWarpMovementToEventTransformEv *) event )->transform, true );                                   // SimMovement::setPosition 0x00595184
 
          // 0x0046c09a: rep movsd, ecx = 13, from the EVENT (esi+0x20) into v+0x478.
          this->publishedTransform = ( (SSHEWarpMovementToEventTransformEv *) event )->transform;
          break;
          }
 
       // 0x0046c0ae.  Types 0x456..0x463, 0x465, 0x468, 0x46a and everything outside the two
       // dispatch ranges land here.  INHERITED from SimObject::processEvent.
       default:
          return SimObject::processEvent( event );
       }
 
    return true;
 }
 
 //=============================================================================================
 // 0x0046c0c0  updateArtilleryState -- 2362 bytes, 0x0046c0c0..0x0046c9f9
 //=============================================================================================
 //
 // Vehicle::processEvent's 0x401 arm.  A TWENTY-FIVE CASE SUB-DISPATCHER on the event's +0x20,
 // driven by a real jump table.
 //
 // THE GHIDRA NAME IS A THIRD OF THE TRUTH AND THE OTHER TWO THIRDS ARE THE FUNCTION. Five of the
 // twenty-five cases do invoke scripts called ArtilleryMissed / ArtilleryHit / ArtilleryOutOfRange /
... (353 more lines: git diff -W 44db2f90d 71beaa0a2 -- src/game/code/ssVehicleModule.cpp)
```

## 60. `ssAreaRunPartDestructionWalk` 0x004756b8 (src/game/code/ssVehicleModule.cpp, 3232 bytes, was DIFF)

2026-12-02 22:04, merge 71beaa0a2.
- ssAreaRunPartDestructionWalk: weapon sweep as one && test, MATCH

```diff
@@ -8603,611 +8563,560 @@ static inline float pdShieldCharge( SSShieldRecord &subsys )   // lea edx,[ebx+0
 // The attacker order, inline in the walk (0x00475ff6 .. 0x00476079): the vehicle and the attacker ride in
 // the inline's parameter slots.  A plain `new` of the 0x1c record; the inline constructors make the two table
 // stores, and all three field stores run on the null path as shipped.
 static inline void pdIssueAttackOrder( Vehicle *target, Int32 attacker )
 {
    Vehicle::OrderAttack *rec = new Vehicle::OrderAttack;
    rec->kind     = 2;
    rec->targetId = attacker;
    rec->heading  = 0;
    ssRunGuardedCallback( target, rec );
 }
 
 //=============================================================================================
 // 0x004756b8 .. 0x00476343   ssAreaRunPartDestructionWalk
 //=============================================================================================
-// OPEN: 856 of 901 / layout 890 (3268 of 3232 bytes). Left: (1) the `new ChannelEvent` temporary
-// and postCurrentEvent's `event` take frame slots (ours 0xb8, shipped 0xb4) where the original has
-// edi and edx; edi is free there in ours, so it is not a liveness clash: adding any local earlier
-// (a named `entry` in the weapon-key sweep) pushes two more into the frame, so it looks like a
-// cap on register candidates and ours has one more candidate somewhere than the original;
-// (2) ssPdFindEntryByCode loads eax before edx (a named `entry` local fixes that, +2 frame slots).
-// Tried: a typed playerManager, dev declared apart, for-loops for code and j, `&&` and nested
-// forms of the sweep test, --probe (no hit). Fixed 2026-11-24: char[8] itoa buffers (the frame),
-// the killer written out with a Vehicle local, postCurrentEvent, the queue walk as a for loop.
-// OPEN (pass 2, opus): 856/901 (890).  `--frame`: ours has two records more before `hud`: the `new ChannelEvent` <temp>
-// (#31 of 91) and postCurrentEvent's <temp> (#32), both weight 3, BELOW THE CUT; ranks #24..#30 are other weight-3 entries
-// (playerManager #30).  `queue` is an evicted candidate (#3) homed at [esp+0x4] in both, so the solve's "queue must not be a
-// register candidate" (899) is the cut read the other way: two entries fewer above, or these two counted earlier.  Tried:
-// one `Int32 i;` shared by the queue walk and the detach loop (801/832), by the queue walk and the weapon sweep's `code`
-// (753/834).  Not tried: a named manager in the death block (it re-reads vehicle+0x44 per use; likely not the original).
-// OPEN (pass 3, opus): 856/901 (890), unchanged.  `--frame` as pass 2 (the ChannelEvent `new` <temp> #31 and postCurrentEvent's
-// <temp> #32 of 91 below the cut; the original keeps the first in EDI, the second in EDX).  The table's weight-3 entries
-// above them: two <temp>s (EAX) and `playerManager` (#30); weight 3.5: `damage`, `displayName`.  The shapes climb (beam 3):
-// one step, `WeaponArray *weaponArray = vehicle->weaponArray;` at the ammo-multiplier test, 858/892 but 3280 bytes (away
-// from 3232): a locator for one more candidate, not kept; `SimManager *manager = vehicle->getManager();` before
-// postCurrentEvent 857/891, 3280 B: the same.  Untried: displayName folded away (the post written in each arm).
-// OPEN (pass 4, opus): 856/901 (890), not compiled this pass: the verdict is pass 2's (two cut <temp>s, 91 entries).  The
-// displayName fold is not the original's: it tests displayName once at 0x004761a4 after both arms.
-// OPEN (pass 5, opus): size 3268 against 3232 (+36: the ChannelEvent `new` <temp> and postCurrentEvent's <temp> homed,
-// each store and reload).  `alloc`: 91 entries, weight-3 ties from #24 to #32, the two at #31/#32.  Tried (grid):
-// `killerId` as a ?: initialiser (851/891, same size), `damage` declared in the weapon loop (857/890), no `damage` local
-// (`&vehicle->esDamageRecord` at both uses: 808/889, 3256 B): the size moves only with damage gone and the score falls.
-// OPEN (pass 6, opus): 899/901 (900), 3232 bytes as shipped.  The cut: the table rewrite with two of the four
-// ssPdTeamsHostileInline parameter temporaries (weight 3, ranks before the ChannelEvent temporaries) out gave 899; the source is
-// the attacker block's last gate nested (`if( .. && ev != 0 ) { if( ssPdTeamsHostileInline( .. ) ) { .. } }`: that expansion's
-// parameters are halved).  Left: the weapon sweep's ssPdFindEntryByCode loads `code` (EDX) before `damage` (EAX), the original
-// the reverse (isKeyMapped just before loads EDX first in both).  Tried: `(void *) damage` (same), `&vehicle->esDamageRecord`
-// (772/898), `!( .. )->queued` (same), `(Damage *) damage` (same), a named `Damage::Component *entry` (769/895).
-// OPEN (pass 7, opus): 899/901 (900).  Tried (grid): `code` as int / UInt32 (the same, or 825/895), `(ESDamage *) damage`,
-// `(Int32) code` (the same), `(void *) &vehicle->esDamageRecord` (772/898).  Not tried: `-O-S` to tell emission from the
-// scheduler (lessons/registers.md, "One instruction out of place").
-// OPEN (pass 8, opus): 899/901 (900).  Emission, not the scheduler: with `#pragma option -O-S` above the function ours
-// already emits `mov edx,edi` (code) before `mov eax,ebp` (damage); the original loads EAX first for this free call
-// (0x00475d83) and EDX first for the member isKeyMapped just before it (args, then `this`).  Tried (one grid):
-// `vehicle->esDamageRecord` in place of the `damage` local in either or both calls (893-898), a named `Damage::Component
-// *entry` for the result (895-896).  Left: a first argument the code generator evaluates first (a conversion with no code?).
-// OPEN (pass 9, opus): 900/901 (900): `damage` declared in the loop body (the optimizer still hoists the lea to EBP) fixed a
-// stack offset.  Left: rule 1 says the find call's `damage` has key 0x40 in the original (EAX first) while isKeyMapped's
-// `this` (the same EBP) has key 0 (EDX first).  Tried: `ESDamage &damage` with `&damage` (899, same code), no local and
-// `vehicle->esDamageRecord` at both uses (825/895: no CSE across the `je`, a lea at each), the lea only in the find call (772).
 bool ssAreaRunPartDestructionWalk( Vehicle *vehicle, void *ev )
 {
    // The parameter stays void * (its callers in other units pass a bare 0); the event is a SimDamageEvent.
    // A separate typed local costs +24 bytes (a register is held for it), so each use casts `ev`.
 
    //-------------------------------------------------------------------------------------
    // 0x004756b8 .. 0x004756d6   prologue and the destruction guard.
    //
    // `alreadyReset` is the BYTE at [esp], zeroed at 0x004756d7 before anything else and used by
    // the weapon arm to run applyToAllComponents exactly once per call however many weapon keys
    // the queue holds.
    //-------------------------------------------------------------------------------------
    if( vehicle->destructionState )                  // 0x004756c4
       return false;                                      // xor eax,eax ; jmp the epilogue
 
    UInt8 alreadyReset = 0;                               // 0x004756d7  mov BYTE [esp],0x0
 
    //-------------------------------------------------------------------------------------
    // 0x004756d7 .. 0x00475735   cache the two servo health ratios.
    //
    // SERVER **OR** GHOST.  `je` at 0x004756ef jumps INTO the block, so a server does it; a client
    // does it only when [+0x5d8] bit 0 is set.  The double setne/and/test pair is one `if`.
    //
    //-------------------------------------------------------------------------------------
    if( SS_PD_ON_SERVER( vehicle ) || vehicle->isLocallyOwned() )
    {
       vehicle->leftServos  =
          ssPdHasEntryWithCode( &vehicle->esDamageRecord, 0x41 );   // 0x00475715
       vehicle->rightServos =
          ssPdHasEntryWithCode( &vehicle->esDamageRecord, 0x42 );   // 0x0047572b
    }
 
    //-------------------------------------------------------------------------------------
    // 0x00475736 .. 0x00475834   the two shield warnings.
    //
    // THE GATE IS THE OPPOSITE WAY ROUND FROM THE BLOCK ABOVE, and that is read off the branch,
    // not assumed: 0x0047574a `je 0x00475835` jumps PAST the block when the manager matches.  So
    // this is CLIENT-SIDE ONLY, on a ghost ([+0x5d8] bit 0 set), and only while the "shield out"
    // bit 0x200 is still clear.
    //
    // Bits 0x200 and 0x100 are set into the DWORD at +0x5d8 and read back through the BYTE at
    // +0x5d9, which is the same word one byte up.  Written the way the instructions do it.
    //-------------------------------------------------------------------------------------
    if( !SS_PD_ON_SERVER( vehicle )
        && vehicle->isLocallyOwned()
        && !vehicle->vehicleStateFlags.test( SS_PD_STATE_SHIELD_OUT ) )         // 0x0047576d, bit 0x200
    {
       // THE TWO COMPARES BELOW ARE WRITTEN AS PLAIN C AND THAT IS DELIBERATE.  Both are
       // `fcomp ; fnstsw ; sahf ; jcc` in the shipped image, and both take the UNORDERED path into
       // the warning arm: `jne` after fcomp is not taken when C3 is set, which a NaN sets, and
       // `jae` is not taken when C0 is set, which a NaN also sets.  So on this compiler
       //     charge == 0.0f   is TRUE for a NaN
       //     charge <  0.25f  is TRUE for a NaN
       // Borland C++ 5.02 under BORLAND.MAK's flags lowers `==` and `<` on floats to exactly that
       // idiom, so the plain operators reproduce the shipped behaviour and an isnan() guard would
       // DIVERGE from it.  This is a claim about this compiler's codegen, not about IEEE; a
       // strict-IEEE compiler would take the other branch for a NaN and the note is here so that
       // is caught rather than discovered.
       if( (Int32) vehicle->shieldRecord.shield != 0                      // 0x00475782
... (496 more lines: git diff -W 44db2f90d 71beaa0a2 -- src/game/code/ssVehicleModule.cpp)
```

## 61. `Reactor::capacity` 0x0054f380 (src/game/code/ssSubsystemState.cpp, 48 bytes, was DIFF)

2026-12-02 20:41, merge 44db2f90d.
- Reactor::capacity matches: type read twice keeps this live

```diff
@@ -111,91 +111,79 @@ static void ssBindBatteryTypeRow( const SSBatteryTypeRow **slot, Int32 key );
 //---------------------------------------------------------------------------------------------
 // THE CONSTRUCTOR -- 0x0054f248, 76 bytes.
 //---------------------------------------------------------------------------------------------
 //
 // The shipped body, in its own order:
 //
 //     reset( &this->ticker )                                      ; 0x0054f251
 //     this->battery = 0                                           ; 0x0054f25b
 //     Vector<Drain>::Vector( &this->drains, 5 )                   ; 0x0054f264
 //     this->type = 0 ; this->level = 0                            ; 0x0054f26d, 0x0054f26f
 //     this->component = 0                                         ; 0x0054f276
 //     this->destroyedAnnounced = 0 ; this->rechargeEnabled = 0               ; 0x0054f27b, 0x0054f27f
 //     set( &this->ticker, 0, 15.0f, 0.0f )                        ; 0x0054f28a
 //     return this                                                 ; 0x0054f28f
 //
 // +0x24 (invMaxHits) IS NOT WRITTEN.  That is not an omission in this transcription: the
 // shipped 76 bytes have no store to it.  Only 0x0054f900 writes it, inside the reactor binder, and
 // only when a component with a positive +0x18 is installed.  The tick reads it at 0x0054f47e under
 // a `component != 0` guard, and the same binder is the only thing that sets both -- so on the
 // shipped image the pair is always consistent, and an UNBOUND record never reaches the read.  The
 // constructor leaves it (and the pad bytes at +0x09 and +0x39) alone, as the shipped one does.
 //
 // THE VECTOR.  The shipped constructor CONSTRUCTS it in place with block size 5.  Here the member's
 // own default constructor does exactly that -- tVector.h:20's VectorDefaultBlockSize is 5, the same
 // immediate as `mov dx,0x5` at 0x0054f260 -- before this body runs, and so does the ticker's.
 //
 //@WRITTEN 0x0054f248 Reactor::Reactor
 Reactor::Reactor()
 {
    // 0x0054f251, `ticker`'s DeltaTimer::DeltaTimer, and 0x0054f264, `drains`' Vector( 5 ), are the member constructors: they run before this
    // body, in declaration order.  The ctor, NOT reset(): it clears elapsed, repeat and tripped and leaves `period` alone, which is why the
    // shipped constructor calls it and THEN set().  (Shipped stores `battery = 0` between the two; `battery` is a raw pointer here, so its
    // store follows both.)
 
    type = 0;                                  // 0x0054f26d
    level = 0.0f;                              // 0x0054f26f
    component = 0;                             // 0x0054f276
    destroyedAnnounced = 0;                               // 0x0054f27b
    rechargeEnabled = 0;                       // 0x0054f27f
 
    // +0x24 (invMaxHits), +0x09 and +0x39 are NOT IN THE SHIPPED 76 BYTES: they are left as the allocation held them.
 
    ticker.set( 15.0f, false, 0.0f );   // 0x0054f283..0x0054f28a
 }
 
 
 //---------------------------------------------------------------------------------------------
 // capacity() -- 0x0054f380, 44 bytes.
 //---------------------------------------------------------------------------------------------
 //
 // The battery contributes its type entry's +0xb4 and the reactor its +0xb8.  DIFFERENT FIELDS OF
 // THE SAME KIND OF RECORD, which is the sort of thing that is invisible if the two are folded.
 //
 // THE SOURCE FORM.  The shipped battery test is `lea r,[s+0x1c] ; cmp [r],0 ; je
 // mov r,[r]` (0x0054f386..0x0054f38e): the member read through a REFERENCE, which is what makes
-// Borland compare in memory instead of loading and testing.  The reactor pointer is a local
-// assigned in the condition.  This body is instruction-for-instruction the shipped one except the
-// register choice: the shipped code keeps `s` in EAX and uses ECX/EDX, this compiles to EDX/EAX/ECX
-// (`add eax,0x1c` for the lea).  No source form tried (17) reproduces that allocation.
-// OPEN: 7 of 15 (layout 7): register choice only, see above; also tried (second pass): an inline SSBatteryRef::capacity() member and a static inline taking the SSBatteryRef or the row by reference (lea edx,[eax+0x1c] comes out right, 12 of 15, but the row is loaded and tested, not compared in memory, and the body grows to 52 bytes), if/else and != 0 forms, a const SSBatteryRef & or pointer local, the sum in a float local, --probe.
-// OPEN (pass 3, opus): 7 of 15; made a member of Reactor (same code, eax still reused for the lea); tried alone: `if( type )` re-reading type->baseCapacity with a `const SSBatteryRef &b` (10 layout, 52 bytes), with battery.row read twice directly (9), `if( !type ) return 0.0f;` early return with t or type, `float c = ...` local.
-// OPEN (pass 4, opus): 7 of 15; ssm live: t and b tie (3 mentions each), t takes EDX and b coalesces with `this` (EAX); the original has b in EDX, t in ECX.  Declaring the reference first (`const SSBatteryTypeRow * const &b = battery.row;`, or `const SSBatteryRef &b = battery;` / a `* const *` pointer, above `t`) gives the original's registers but hoists the lea and turns `cmp [edx],0` into load-and-test (11 layout, 52 bytes).  Also tried, alone: `t->baseCapacity + ( b ? .. )`, `b != 0 ?`, `if( ( t = type ) )`, `T *t = type; if( t )`, `this->battery.row`, a `const SSBatteryRef *r = &battery` local, `if( type )` with b in place (10, 52 bytes).
-// OPEN (pass 5, opus): 7 of 15; the bytes are this body's exactly but for registers (t ECX, the &battery.row reference EDX, this stays EAX).  Tried, each alone: `const SSBatteryRef &r = battery;` after `t = type` with `r.row ? r.row->capacity` (13 layout, 52 bytes: lea edx right, but r.row is loaded and tested, not cmp [edx],0); conversion `operator const SSBatteryTypeRow *()` and `operator->` on SSBatteryRef with `battery ? battery->capacity` (9 at best, `if( type )` in place); `battery.row` read twice in place; the whole as one `?:`; the reference declared above t (11).
-// OPEN (pass 6, opus): 7 of 15; --scratch: "not explained by the round" (request #1, the load of b's row: ours ECX, the original EDX): candidates' colouring, not the round (ours b coalesces with this in EAX; the original keeps b in EDX, t in ECX).  Tried: shapes readlocal,chainsplit,asgncond --climb (nothing), `const SSReactorTypeRow * const &t = type; if( t )` (4), `if( type )` with `t` a reference declared after b (10 layout, 52 bytes).
-// OPEN (pass 7, opus): colouring: model right (this EAX, b 1.51 EAX, t 1.50 EDX); b has no conflict with this (b's defining node leaves b out, nothing after mentions this); the original's b EDX / t ECX needs this live in a node where b is live.  Tried alone: `b ? battery.row->capacity` (8 layout, 52 bytes), `battery.row ? b->capacity` (8, 52), `b != 0 ?` (7).
-// OPEN (1.004, opus): 1.004 0x005518c8 is the same 15 instructions with the same registers (the row fields 8 further: +0xbc/+0xc0): no evidence.
-// OPEN (pass 8, opus): 7 of 15, not a referent (`--class`'s "only ours: #0x1c" is the `add eax,0x1c` for the lea); tried alone: the matched sibling ssSubsystemLevelFraction's form (`if( ( t = type ) == 0 ) return 0.0f;` then b, 3/5), with a `float c` local (3/5), `T *t = type; if( t != 0 )`, `const T * const *b = &battery.row;`, `const SSBatteryRef &r = battery;` then b = r.row (all 7, same code).
-// OPEN (pass 9, opus): PROVEN: `this` is live through the return expression in the original.  --scratch: request #1 (the row load) takes EDX in the original, which the round gives only if EAX and ECX are both held there (EAX = this, ECX = t); and the diagnostic `float c = ( b ? .. ) + t->baseCapacity; (void) this; return c;` gives every register of the original (only the fstp/fld of c extra).  --ranges: ours has this live at 182, 184 only, b only at 185.  An inline expansion puts b's definition and use in ONE node with this (member inline `float batteryCapacity() const { const SSBatteryTypeRow * const &b = battery.row; return b ? b->capacity : 0.0f; }`: this/b/t EAX/EDX/ECX, the original's), but every inline form turns `cmp [edx],0` into `mov eax,[edx]; test eax,eax` (12 layout, 52 bytes; `b != 0`, `if( b ) return`, a `const SSBatteryRef &r` body, `capacityWith( t )` the same or worse); static inlines on the row reference, the SSBatteryRef, the Reactor (pointer or reference) likewise (11-13, 52-56 bytes); reference-returning getters (`batteryRow()`) fold to ours exactly; one-expression `type ? .. : 0.0f` forms re-read (48 bytes but 7-9); `( t = type )` with `type->baseCapacity` re-reads; `b == 0 ? 0.0f : ..` worse.  Still to find: a non-inline mention of `this` in the return statement that emits no code.
+// Borland compare in memory instead of loading and testing.  `type` is read twice: the second read
+// reuses the test's load (ECX) and keeps `this` live in EAX, so the reference takes EDX.
 //@WRITTEN 0x0054f380 ssSubsystemCapacity
 float Reactor::capacity() const
 {
-   const SSReactorTypeRow *t;
-   if( ( t = type ) != 0 )                       // 0x0054f380..0x0054f384
+   if( type )                                    // 0x0054f380..0x0054f384
    {
       const SSBatteryTypeRow * const &b = battery.row;
-      return ( b ? b->capacity : 0.0f )             // 0x0054f386..0x0054f398
-             + t->baseCapacity;                         // 0x0054f39e
+      return type->baseCapacity                     // 0x0054f39e (the test's load, read again)
+             + ( b ? b->capacity : 0.0f );             // 0x0054f386..0x0054f398
    }
    return 0.0f;                                  // 0x0054f3a5
 }
 
 
 //---------------------------------------------------------------------------------------------
 // 0x0054f294, 92 bytes.  Ghidra: getSubsystemScaledLevel.
 //---------------------------------------------------------------------------------------------
 //
 // IT RECOMPUTES THE CAPACITY INLINE rather than calling 0x0054f380 -- 0x0054f2a7..0x0054f2c5 is a
 // byte-for-byte copy of that function's body, the reference form included.  0x0054f2c5..0x0054f2df
 // is types.h's IsZero(cap) with its default EQUAL_F: the by-value copy at [esp], `cap*cap < 1e-12`
 // (setb, so TRUE when unordered), the bool materialised and tested.
 //@WRITTEN 0x0054f294 ssSubsystemLevelFraction
```

## 62. `SimGui::GuiFancyList::columnAtPoint` 0x004fb070 (src/engine/SimGui/code/simGuiFancyList.cpp, 408 bytes, was DIFF)

2026-12-02 20:13, merge 02ad520be.
- GuiFancyList::columnAtPoint MATCH: toLeft, toRight declared at the top

```diff
@@ -695,107 +695,84 @@ void GuiFancyList::dragScrollColumn(const Event &event)
 // GuiFancyList::getMouseCursorTag -- 0x004fafc0 (slot 40).  Drag modes 1 and 2 have their own
 // cursors (0x224de, 0x224da); mode 3 and anything off a header divider fall back to the control's
 // own tag ([+0x184]); the header hit-test says whether the canvas cursor is within 4 px of a
 // divider.
 //@WRITTEN 0x004fafc0 GuiFancyList::getMouseCursorTag
 Int32 GuiFancyList::getMouseCursorTag()
 {
    switch (m_dragMode)                                // 0x004fafcf..0x004fafd6
    {
       case 3:
          return mouseCursorTag;                       // 0x004fafd8
       case 1:
          return IDCUR_COLUMN_RESIZE;                              // 0x004fafe3
       case 2:
          return IDCUR_GRAB;                              // 0x004fafea
    }
    Point2I pt = globalToLocalCoord(root->getCursorPos());   // 0x004faff1..0x004fb021
    Int32 col;
    bool  nearDivider, leftHalf;
    if (columnAtPoint(true, &col, pt, &nearDivider, &leftHalf) && nearDivider)   // 0x004fb04f 0x004fb059
       return IDCUR_COLUMN_RESIZE;
    return mouseCursorTag;                             // 0x004fb062
 }
 
 // 0x004fb070 -- the column under a control-local point, in the header band (inHeader) or the row
 // area.  *col is left at the hit column, *nearDivider says the point is within 4 px of either
 // edge, *leftHalf that it is left of the column's middle.  Fixed columns are tested from x = 0,
 // then the scrolling ones from the scrolled content rect.
-// OPEN: columnAtPoint, 42 of 150: the original keeps inHeader in [ebp-1], x in edx and pt.x in eax; ours allocates differently. Tried: --probe, named toLeft/toRight locals, | instead of ||.
-// OPEN (pass 2, opus): 42/150 (71).  The original homes inHeader to [ebp-1] at entry, so the min ternary runs in eax/edx -> ecx and x lives in edx, right in eax (ours: inHeader stays in dl, x in eax, right in edx); in the hit arm both differences (pt.x - x, right - pt.x) are computed before the first compare, into ecx and ebx (esi reused).  tried: min( m_numColumns, m_fixed.x ) both orders and the two other ternary spellings (69-71), the inHeader test as two `&&` ifs, two `if`s and one ?: condition (53-68), every order of the first three statements (72-73), --probe (no gain).
-// OPEN (pass 3, opus): unchanged, 42/150 (71).  The eviction of inHeader is reproduced by a mention of it after the
-// getScrollColumnRect call (a bare `inHeader;` after `RectI r;` or before the last return: 77 layout, inHeader homed to
-// [ebp-1], the min ternary in eax/edx -> ecx as the original), so the original's inHeader lives past that call or is read
-// there; with it, x still takes EAX and right EDX (the original: x EDX, right EAX, the sum built in ECX and copied).  Tried
-// on top of that mention: toLeft/toRight locals computed before the `||` (75), `Int32 right; right = ..;` (77); alone:
-// `else { if( .. ) return false; }` (71), `x = x + ( right - x ) / 2` (71).  Not kept: the bare mention is a locator.
-// OPEN (pass 4, opus): 42/150 (71).  --flow: the same blocks; its "low byte of the first stack argument" at 0x004fb162 is
-// kuna reading EAX's upper bytes at `mov al,1` (EAX held leftHalf, [ebp+8]), not a bool parameter: noise.  Not reworked.
-// OPEN (pass 5, opus): 128/150 (144 layout), 396 against 408 bytes; --flow: same computation.  `ssm alloc --solve`: x must
-// rank below right.  Done by ONE `right` declared at the top for both loops and the scrolling loop's own `left` (x split in
-// two): 126/140; then `toRight`, `toLeft` named in that order before the `||` in both loops: 128/144.  Left: the original
-// reads pt.x afresh for each difference (`mov ecx,[pt.x]` .. `mov esi,[pt.x]`) where ours reuses the compare's ECX.  Tried:
-// the locals in the other order (124/138), one declaration with a comma (124), `!( .. >= 4 && .. >= 4 )` (same), an
-// `else if` pair (62), only toRight named (125); --shapes --climb: nothing.
-// OPEN (pass 6, opus): 128/150 (144).  `alloc --against --solve` on this body: not solved by priorities (99 compiles); the best,
-// `toLeft` out of the colouring and toRight above @temp6, gives 132 exact but a worse distance (22 -> 48): what is left is not a
-// weight.  The table shows `pt` address-taken (a by-value struct), so the difference is a reuse of the compare's pt.x load
-// (ECX) in the arm, which the original reloads twice.  Tried in the first loop: toLeft before toRight (125), the test written
-// out without locals (127), only toRight named with `pt.x - x` in the test (126), `-( pt.x - right )` (127).
-// OPEN (pass 7, opus): colouring: the named candidates agree (alloc --against); the difference is pt.x reloaded twice in the arm (ECX, ESI) where ours reuses the compare's ECX: not a colouring question.  Tried in the first loop: `pt.x < right` (128, as now), `right - pt.x > 0` (127), no locals in the test (127), only toRight named (126).
-// OPEN (pass 8, opus): 128/150 (144), not changed.  --flow: same computation; no Tribes counterpart (darkstar has no
-// columnAtPoint); --probe-accessor: 0 sites (pt is a by-value Point2I).  Left as pass 7: pt.x reloaded for each difference.
 //@WRITTEN 0x004fb070 GuiFancyList::columnAtPoint
 bool GuiFancyList::columnAtPoint(bool inHeader, Int32 *col, Point2I pt, bool *nearDivider, bool *leftHalf)
 {
    Int32 fixedCols = m_numColumns > m_fixed.x ? m_fixed.x : m_numColumns;   // 0x004fb08d
    Int32 x = 0;
    Int32 right;
+   Int32 toLeft, toRight;
    *nearDivider = false;                              // 0x004fb0a5
    if (inHeader)                                      // 0x004fb0ad
    {
       if (pt.x < 0 || pt.y < 0 || pt.x >= extent.x || m_headerHeight < pt.y)   // 0x004fb0b4 0x004fb0bb 0x004fb0c5 0x004fb0d2
          return false;
    }
    else if (pt.x < 0 || m_headerHeight > pt.y || pt.x >= extent.x || extent.y <= pt.y)   // 0x004fb0e0 0x004fb0eb 0x004fb0f5 0x004fb102
       return false;
    for (*col = 0; *col < fixedCols; (*col)++)         // 0x004fb10d 0x004fb174
    {
       right = m_columns[*col].width + x;              // 0x004fb120
       if (right > pt.x)                               // 0x004fb129
       {
-         Int32 toRight = right - pt.x;
-         Int32 toLeft = pt.x - x;
+         toLeft = pt.x - x;
+         toRight = right - pt.x;
          if (toLeft < 4 || toRight < 4)
             *nearDivider = true;
          x += (right - x) / 2;                        // 0x004fb147..0x004fb150
          *leftHalf = x > pt.x;                        // 0x004fb15a
          return true;
       }
       x = right;
    }
    RectI r;
    if (getScrollColumnRect(&r))                    // 0x004fb17b 0x004fa1c0
    {
       Int32 left = m_scroll.x + r.upperL.x;           // 0x004fb18d
       for (*col = m_fixed.x; m_numColumns > *col; (*col)++)   // 0x004fb195 0x004fb1fc
       {
          right = m_columns[*col].width + left;
          if (right > pt.x)                            // 0x004fb1b1
          {
-            Int32 toRight = right - pt.x;
-            Int32 toLeft = pt.x - left;
+            toLeft = pt.x - left;
+            toRight = right - pt.x;
             if (toLeft < 4 || toRight < 4)
                *nearDivider = true;
             left += (right - left) / 2;
             *leftHalf = left > pt.x;                  // 0x004fb1e2
             return true;
          }
          left = right;
       }
    }
    return false;                                      // 0x004fb1fe
 }
 
 // 0x004fb208 -- repaint, then (from the row-area rect of 0x004fa224) clamp the vertical scroll so
 // the rows do not end above the view, and scroll the selected (non-fixed) row fully into view.
 //@WRITTEN 0x004fb208 GuiFancyList::scrollSelectionIntoView
```

## 63. `SimGui::GuiCompList::loadPlaceholderSlotBitmaps` 0x004eadd8 (src/game/code/ssGuiCompList.cpp, 1739 bytes, was DIFF)

2026-12-02 18:32, merge 8c39c30f4.
- ssGuiCompList: loadPlaceholderSlotBitmaps matches (declaration and copy order)
- ssGuiCompList: loadPlaceholderSlotBitmaps field copies in label/small/large order

```diff
@@ -311,259 +311,239 @@ bool GuiCompList::moveWeaponQuota( Int32 newId, Int32 oldId )
 // 0x004ea91c, 1212 B.  The skin page's cells: the placeholder first, then one per skin bitmap `skins\<def tag>_*.bmp` that is 8 bit and no
 // larger than the placeholder.  Returns the index of the cell whose file is the shape's current skin texture (0 when none).
 //@WRITTEN 0x004ea91c GuiCompList::loadNoWeaponLBitmap
 Int32 GuiCompList::loadNoWeaponLBitmap()
 {
    m_skinPage = true;
    Int32 current = 0;
    Component *cell = new Component;
    SSTargetQuery494Reply query;
    query.type = SS_QUERY_TARGET_494;
    query.teamMask = 0;
    query.definitionBase = 0;
    query.displayText = 0;
    m_notifiedObject->processQuery( &query );
    ESShapeInstance *shape = static_cast<ESShapeInstance *>( query.shapeInstance );
    char baseName[ 256 ];
    char activeName[ 256 ];
    shape->shapeCopyBaseWildcardTextureName( baseName );
    shape->shapeCopyWildcardTextureName( activeName );
    cell->smallIcon = SimResource::loadByName( manager, baseName, true );
    if( !bool( cell->smallIcon ) )
       cell->smallIcon = SimResource::loadByName( manager, "no_weapon_l.bmp", true );
    cell->largeIcon = SimResource::loadByName( manager, baseName, true );
    if( !bool( cell->largeIcon ) )
       cell->largeIcon = SimResource::loadByName( manager, "no_weapon_l.bmp", true );
    GFXBitmap *placeholder = cell->smallIcon;
    Vector<Component *> *cells = &m_components;
    cells->increment();
    cells->last() = cell;
 
    WIN32_FIND_DATA find;
    char pattern[ 128 ];
    sprintf( pattern, "skins\\%s_*.bmp", static_cast<Vehicle *>( m_notifiedObject )->vehicleDefinition->tag );
    HANDLE search = FindFirstFile( pattern, &find );
    if( search != INVALID_HANDLE_VALUE )
    {
       do
       {
          char path[ 256 ];
          sprintf( path, "skins\\%s", find.cFileName );
          Resource<GFXBitmap> skin( SimResource::loadByName( manager, path, true ) );
          if( bool( skin ) && skin->bitDepth == 8 && placeholder->width >= skin->width && placeholder->height >= skin->height )
          {
             skin->paletteIndex = 8;
             Component *skinCell = new Component;
             skinCell->secondLabel = stringTable.insert( find.cFileName, true );
             skinCell->smallIcon = skin;
             skinCell->largeIcon = skin;
             if( stricmp( activeName, path ) == 0 )
                current = m_components.size();
             Vector<Component *> *skinCells = &m_components;
             skinCells->increment();
             skinCells->last() = skinCell;
          }
       } while( FindNextFile( search, &find ) );
    }
    setCellCount( m_components.size() );
    return current;
 }
 
 // 0x004eadd8, 1740 B.  Builds the cell for item `code` (0 = the slot's "empty" placeholder) and appends it: the item's icon file names,
 // labels and numbers come from the component registry (slots 0..7) or the weapon table (8..13); a cell is made only when the
 // availability test passes.  The list's cell count and extent follow (the inline setCellCount).
-// OPEN: 419 of 523 (443 by layout).  Same instructions, scratch registers rotated from the local initialisers on: the original zeroes through eax, ecx
-// first, and tag2 (+0x10) takes the early ecx zero where ours gives it to tag1.  ssm try: the declaration block as one declarator per type, `0` for
-// `0.0f`, grouped: identical code.
-// OPEN (pass 2, opus): 433/523 (443).  The original zeroes +4 from eax, holds the early ecx zero for +0x10 and re-zeroes eax/edx for +8/+0xc; tried: every order of the first five declarations (slots move: 350-358), `tag1 = tag2 = 0;` after plain declarations, `smallB = largeB = 0; tag1 = tag2 = 0;`, `Int32 tag1, tag2 = tag1 = 0;`, assignments after the declarations with only tag2 initialised (432-433, or 366 when slots move).
-// OPEN (pass 3, opus): 433/523 (443), unchanged.  Sweep d chain refused: `Int32 tag2 = 0;` after `oversize`, the mass ternary as if/else, `( &m_components )->increment(); ( &m_components )->last() = cell;` (an addrinline locator) give layout 475 but exact 377; with `m_components.increment(); m_components.last() = cell;` instead 457 / 378; every step alone drops exact (419, 334, 417) and the if/else changes the size (1727 against 1739).  Sweep e (tag2 last, a switch, a named string local) 446 / 312: refused.
-// OPEN (pass 4, opus): 433/523 (443), not changed.  Read from the head of the bytes: the zeros come as eax,ecx (before the `code`
-// spill) -> [+4] eax, then a fresh eax/edx for [+8]/[+0xc], the early ECX for [+0x10]; ours gives the early ECX to [+0xc] and a
-// fresh EDX to [+8].  Everything after is the same code one rotation step off.  `ssm similar`: the slot switch is the shape of
-// Vehicle::applyLoadoutSlotByCode (ssVehicleModule.cpp L10340) and the cell append that of loadNoWeaponLBitmap L355, both
-// matched and both as ours.  Tried: smallB and tag2 initialised, largeB/tag1 assigned after; all four declared bare and
-// assigned `smallB, tag2, largeB, tag1`; `NULL` for 0; `bool found = false, oversize = false;`; oversize declared first (slots
-// move, 424): the assignment order does not change the code (the compiler orders the stores itself).
-// OPEN (pass 5, opus): 433/523; --scratch (291 of 32177 buffer instructions found, so read with care): first divergence #4,
-// `Int32 techLevel = 0;` "requested as {EAX}: a candidate", inherited to #10; its pairing of the head's zeros (orig EDX for
-// largeB, ECX for tag1) disagrees with the bytes (+8 EAX, +0xc EDX, +0x10 ECX: the second request is tag2's zero, held in ECX
-// until after +0xc is stored).  By the round the original asks +4, +0x10, +8, +0xc, then finds ECX busy at techLevel (a new
-// round): tag2's zero is requested second.  No form tried this pass.
-// OPEN (pass 6, opus): 433/523; the repaired `--scratch` now names #1 (largeB's zero EDX, the original EAX: "a candidate"),
-// which fits pass 5's reading (the original's second request is tag2's ECX zero, then a new round for +8/+0xc).  Not worked
-// this pass (budget): the forms that put tag2's zero second without moving its slot are still to find.
 //@WRITTEN 0x004eadd8 GuiCompList::loadPlaceholderSlotBitmaps
 void GuiCompList::loadPlaceholderSlotBitmaps( Int32 code )
 {
+   const char *smallA = 0;
    const char *smallB = 0;
+   const char *largeA = 0;
    const char *largeB = 0;
    Int32 tag1 = 0;
    Int32 tag2 = 0;
    bool found = false;
    bool oversize = false;
    Int32 techLevel = 0;
    Int32 classMask = 7;
    Int32 sizeClass = 0;
    Int32 optionalInfo = 0;
    float combatValue = 0.0f;
    float mass = 0.0f;
-   const char *smallA = 0;
-   const char *largeA = 0;
 
    switch( m_slotIndex )
    {
       case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 7:
       {
       if( code == 0 )
       {
          MountPoint *slot = static_cast<Vehicle *>( m_notifiedObject )->mountSlotAt( m_slotIndex );
          switch( slot->desc->allowedComponentTypes )
          {
             case 0x10:
                smallA = "no_reactor_s.bmp";
                largeA = "no_reactor_l.bmp";
                break;
             case 4:
                smallA = "no_engine_s.bmp";
                largeA = "no_engine_l.bmp";
... (147 more lines: git diff -W 57e125e2f 8c39c30f4 -- src/game/code/ssGuiCompList.cpp)
```

## 64. `Herc::locoTestImage` 0x0049f8fc (src/game/code/ssMissionLoco.cpp, 1160 bytes, was DIFF)

2026-12-02 17:00, merge 57e125e2f.
- Herc::locoTestImage matches: no block around the terrain surface; OPEN notes

```diff
@@ -1590,280 +1590,265 @@ void Herc::updateAimingLocomotionStateB()
 //---------------------------------------------------------------------------------------------
 // A5 -- 0x0049f5a4, warpMovementToEventTransform.  839 bytes, WHOLE.
 //
 // GHIDRA'S NAME IS RIGHT AND INCOMPLETE.  It does apply a transform carried by the event, but the
 // first half is a FREE-SPACE SEARCH: before the object is moved it asks the container database
 // whether anything else already occupies the destination, and raises the destination in Z until
 // nothing does.
 //
 // THE RETURN VALUE IS ALWAYS FALSE.  0x0049f8de `xor eax,eax` is the single exit for every path,
 // including the one that does nothing.  A1's 0x405 arm jumps straight to its own epilogue, so
 // Herc::processEvent returns FALSE for event 0x405 -- which is the only event type of the eleven
 // in its jump table that does.
 //
 // THE QUERY RECORD IS SimContainerQuery, FIELD FOR FIELD.  inc/simContainer.h:41 declares
 // { SimObjectId id; UInt32 type; UInt32 mask; UInt32 detail; Box3F box; } == 0x28 bytes, and the
 // shipped record at [esp+0x54] is id=[herc+0x3c], type=-1, mask=0x4200, detail=0, box.min at +0x10,
 // box.max at +0x1c.  The list is a SimContainerList and the field the loop tests, list+0x04, is
 // RVector::element_count (inc/tRVector.h:36).  Neither header was written to fit this reading; that
 // is the second source for the whole loop, and it also identifies [herc+0x3c] as the SimObjectId.
 //
 // THE RETRY COUNTER IS NEVER INCREMENTED, AND THAT IS REPRODUCED.  `xor edi,edi` at 0x0049f699 is
 // OUTSIDE the loop; the loop body 0x0049f69b..0x0049f768 contains no write to EDI, no `rep movs`
 // and no call that may clobber it (EBX/ESI/EDI/EBP are callee-saved in this ABI); and the loop
 // closes with `cmp edi,0x64 ; jl`.  So the hundred-attempt guard never fires and the ONLY exit is
 // the container query coming back empty.
 //
 // THIS IS NOT TIDIED.  It is not a transcription error -- the bytes were read twice -- and it is
 // not obviously harmless: the loop terminates for every input where the search eventually finds
 // empty space, which is every input where the mask 0x4200 objects are bounded in Z, and hangs
 // otherwise.  Writing `attempt++` would make the shipped hang impossible and would be a divergence
 // on a path a differential gate could actually reach.  Left as shipped, labelled here.
 //
 // THE 17-BYTE GAP TO THE JSON SPAN IS A POOL: one alignment byte at 0x0049f8eb, then 2.0f, 10.0f,
 // 0.0f, 1.0f at 0x0049f8ec.  All four are loaded by this body.
 //---------------------------------------------------------------------------------------------
 //@WRITTEN 0x0049f5a4 Herc::warpMovementToEventTransform
 bool Herc::warpMovementToEventTransform( const SimObjectTransformEvent *ev )
 {
    TMat3F xf = ev->tmat;                                                    // 0x0049f5b0
 
    // 0x0049f5e4.  The whole search runs only on manager 1.
    if( manager != 0 && manager == SimGame::get()->getManager( SimGame::SERVER ) )
    {
       // 0x0049f606.  One scalar out of the definition, used for all three axes, doubled.
       const float radius = vehicleDefinition->collisionRadius;
       Point3F extent( radius, radius, radius );
       extent *= 2.0f;                                                       // ds:0x0049f8ec
 
       // 0x0049f66d.  findObject(manager, 7) -- the same manager slot A4 uses with the same id.
       SimContainer *container = static_cast<SimContainer *>( manager->findObject( (SimObjectId) 7 ) );
       SimContainerQuery query;
       query.id     = getId();
       query.type   = (UInt32) -1;
       query.mask   = 0x4200;
       query.detail = 0;
       register Int32 attempts = 0;                                          // 0x0049f699  NEVER incremented -- see above
       do
       {
          query.box.fMin = xf.p;
          query.box.fMin -= extent;
          query.box.fMax = xf.p;
          query.box.fMax += extent;
 
          SimContainerList list;
          container->findIntersections( query, &list );                      // vtable +0x8c, the answer discarded
          if( list.size() == 0 )
             break;
          xf.p.z += 10.0f;                                                   // ds:0x0049f8f0
       } while( attempts < 0x64 );
    }
 
    // 0x0049f76e.  With the HUD attached the object is NOT moved -- only three dwords are recorded.
    if( hudAttached )
       cockpitPoint = ev->tmat.p;
    else
    {
       // 0x0049f79b.  The transform actually applied: the event's rotation, the possibly-raised p.
       (void) SimMovement::setPosition( xf, true );                          // 0x00595184, by value
 
       // 0x0049f7d5.  rep movsd, ecx = 13 -- the object's OWN transform, after the move, into +0x478.
       publishedTransform = transform;
 
       // 0x0049f7e8.  Two `fld 0.0f` chains.  STORE ORDER IS THE SHIPPED ONE.
       throttleCommand = steerCommand = acceleration = desiredSpeed = yawVelocity = 0.0f;
       throttleCommandRate = steerCommandRate = 0.0f;
       movementResetWord = 0;
 
       // 0x0049f826.  SPEED AXIS FIRST, then yaw.  Each site pushes 0x0 FIRST, then 0x3e800000 (0.25f).
       if( controlAxes[ 1 ] )
          ssStartTimedTransition( controlAxes[ 1 ], 0.0f, 0.25f );
       if( controlAxes[ 0 ] )
          ssStartTimedTransition( controlAxes[ 0 ], 0.0f, 0.25f );
 
       // 0x0049f852.  Store order: +0xce4, +0x504, then the three at +0xcf8.
       surfaceLiftState = 0;
       forwardSpeed = 0;
       lastDesiredVelocity.set();
 
       // 0x0049f876.  A zero vector built on the stack and handed to setLinearVelocity.
       setLinearVelocity( Vector3F( 0.0f, 0.0f, 0.0f ) );                    // 0x0059494c
 
       // 0x0049f89f.  The manager test AGAIN, on the same field, for the replication tail.
       if( manager != 0 && manager == SimGame::get()->getManager( SimGame::SERVER ) )
       {
          // +0xcb8 is SSTimeSlice::lastSlice (inc/ssTimeSlice.h:11), so this backdates a time by one
          // second into +0xb6c.
          lastReplicateTime.value = snapshotTimeSlice.lastSlice - 1.0f;      // ds:0x0049f8f8
          replicateSpawnStateAndMark();                                      // 0x0049f8cd -> 0x004a4c04 + setMaskBits (r22 S1)
          setMaskBits( 0x800 );                                              // 0x0059a40c
       }
    }
    return false;
 }
 
-// OPEN: 293/294. Differs: original stores the sentinel [esp] after the `lea eax,[esi+0xbc]` of the pos copy, ours before (world.z through
-// eax was fixed by the m_mul inline). ssm try: pos/groundZ/terrain declaration orders and split declarations, `Point3F pos(...)`,
-// getTransform().p, getLinearPosition(), groundZ uninitialised or `groundZ( K )`, --probe: all worse or equal.
-// OPEN (pass 2, opus): --shapes --climb: `float savedZ;` declared FIRST in the function (before terrain), assigned at its use,
-// gives every instruction (294 layout) but a frame 4 bytes larger (1164 B, 227 exact): so a variable declared ahead of the
... (164 more lines: git diff -W 584cab274 57e125e2f -- src/game/code/ssMissionLoco.cpp)
```

## 65. `SimGui::GuiEncyEntry::drawControlBorderBox` 0x00502bac (src/game/code/ssGuiEncyEntry.cpp, 279 bytes, was DIFF)

2026-12-02 17:00, merge 57e125e2f.
- GuiEncyEntry::drawControlBorderBox matches: the border lines' points not in blocks

```diff
@@ -97,55 +97,29 @@ DWORD GuiEncyEntry::onMessage( SimObject *sender, DWORD msg )
 //@WRITTEN 0x00502b6c SimGui::GuiEncyEntry::onRender
 void GuiEncyEntry::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
 {
    drawControlBorderBox( sfc, offset );
    drawFontTextAtIndent( sfc, offset );
    drawFontTextRow( sfc, offset );
    drawLabelWithBitmap( sfc, offset );
 }
 
-// OPEN: 85 of 88; only the box: the original copies offset.x (mov edx,edi) and adds extent.x after loading extent.y, ours before.  Tried: RectI from points / operator+ / operator() / = RectI(...), operand orders of the sums, --probe (no hit).
-// OPEN (pass 2, opus): 85/88, the same three.  Tried: `RectI box; box.upperL = offset; box.lowerR.set( .. )` (73), upperL.set
-// and lowerR.set (79), four field stores (75), `box.upperL = offset; box.lowerR = offset; box.lowerR += extent` (72),
-// `RectI box( offset, offset ); box.lowerR += extent` (70), `RectI box( offset, extent ); box.lowerR += offset` (70),
-// `RectI box( offset.x, offset.y, extent.x, extent.y ); box.lowerR += offset` (78), `Point2I lr( .. ); RectI box( offset, lr )`.
-// OPEN (pass 3, opus): 85/88; the same instructions, three scheduled one place off.  Tried: the pointer constructor `RectI box(
-// &offset, &lr )` with `Point2I lr( .. )` (74) or `lr = offset; lr += extent` (71); `RectI box; box( .. four .. )` and the sums as
-// `extent.x + offset.x` (85).
-// OPEN (pass 4, opus): 85/88.  Read from the bytes first: the four lines are ours (slots: line 1 its own pair, lines 2 and 3 one
-// shared pair, line 4 its own); the head reads offset.x ONCE (EDI, copied to EDX for upperL.x) but offset.y TWICE (ESI for
-// upperL.y, ECX for the sum), and extent.x/extent.y into EBP/EAX with offset added to them.  Tried (alt, alone): `RectI box(
-// offset, Point2I( offset.x + extent.x, offset.y + extent.y ) )` (74 layout), `extent.x + offset.x` / `extent.y + offset.y`
-// (85), `Point2I ul = offset;` with ul.x/ul.y (77), `RectI box( offset, extent + offset )` (72), `Point2I lr = extent; lr +=
-// offset; RectI box( offset, lr )` (73).
-// OPEN (pass 5, opus): 85/88; --scratch: every request with a known original register agrees with the round: the three
-// instructions are scheduled one place off, no scratch register differs.  Not retried.
-// OPEN (pass 6, opus): 85/88.  The sweep's locator (`Int32 x = offset.x;` for the box, then `x = box.upperL.x;` for the first
-// line's from) reuses one variable for two values.  Tried singly: `Int32 x = offset.x;` for the box alone (74/75), `right`
-// (76), `bottom` (74/77), `width = extent.x` (76), `height = extent.y` (74/75), the bottom line's `y = box.lowerR.y - 1` (74/77),
-// the first rule's `ruleX` (77/78); x also for the first line's from (41/79), for the box's right too (29/76), for every
-// box.upperL.x (29/62).  Left: the natural value the locator stands for.
 //@ 0x00502bac
-// OPEN (pass 7, opus): colouring: every candidate the original names has its register (alloc --against); the difference is the order of the box copy's loads and adds (scheduling).
 void GuiEncyEntry::drawControlBorderBox( GFXSurface *sfc, const Point2I &offset )
 {
    RectI box( offset.x, offset.y, offset.x + extent.x, offset.y + extent.y );
-   {
-      Point2I from( box.upperL.x, box.upperL.y );
-      Point2I to( box.lowerR.x, box.upperL.y );
-      sfc->drawLine2d( &from, &to, ENCY_RULE_COLOR );
-   }
+   Point2I from( box.upperL.x, box.upperL.y );
+   Point2I to( box.lowerR.x, box.upperL.y );
+   sfc->drawLine2d( &from, &to, ENCY_RULE_COLOR );
    Point2I ruleFrom, ruleTo;
    ruleFrom.set( box.upperL.x + ENCY_RULE_DATE_RIGHT, box.upperL.y );
    ruleTo.set( box.upperL.x + ENCY_RULE_DATE_RIGHT, box.lowerR.y );
    sfc->drawLine2d( &ruleFrom, &ruleTo, ENCY_RULE_COLOR );
    ruleFrom.set( box.upperL.x + ENCY_RULE_TEXT_LEFT, box.upperL.y );
    ruleTo.set( box.upperL.x + ENCY_RULE_TEXT_LEFT, box.lowerR.y );
    sfc->drawLine2d( &ruleFrom, &ruleTo, ENCY_RULE_COLOR );
-   {
-      Point2I from( box.upperL.x, box.lowerR.y - 1 );
-      Point2I to( box.lowerR.x, box.lowerR.y - 1 );
-      sfc->drawLine2d( &from, &to, ENCY_RULE_COLOR );
-   }
+   Point2I bottomFrom( box.upperL.x, box.lowerR.y - 1 );
+   Point2I bottomTo( box.lowerR.x, box.lowerR.y - 1 );
+   sfc->drawLine2d( &bottomFrom, &bottomTo, ENCY_RULE_COLOR );
 }
 
 //@ 0x00502cc4
```

## 66. `SimGui::WaitRoomDelegate::load` 0x0053f410 (src/game/code/ssWaitRoomDelegate.cpp, 3783 bytes, was DIFF)

2026-12-02 16:24, merge 584cab274.
- WaitRoomDelegate::load matches: the first loop's counter has no scope of its own

```diff
@@ -468,332 +468,292 @@ bool WaitRoomDelegate::onAdd()
 // The shipped screen setup, called by handleGUIMessage after setContentControl.  Ghidra calls it handleWaitRoomAction.  No Parent call.
 //@WRITTEN 0x0053efd8 SimGui::WaitRoomDelegate::onNewContentControl
 void WaitRoomDelegate::onNewContentControl( Control *oldGui, Control *newGui )
 {
    PlayerPacketStreamClient *psc = (PlayerPacketStreamClient *) manager->findObject( PlayerPSCId );
    if( psc->ssIsPlaybackView() )
    {
       m_canvas->setPlaybackInputOff( true );              // 0x0053f01d
       Console->evaluate( "clientCursorOff();" );
    }
 
    if( !Console->getBoolVariable( "Gui::NoAutoCreate", false ) )
    {
       m_chatReceive = new GuiChatRecieve;
       m_chatReceive->position.set( 8, 0xc );
       manager->addObject( m_chatReceive );
       Control *group = newGui->findControlWithTag( IDCRV_WINDOW );
       group->addObject( m_chatReceive );
       m_chatReceive->onWake();
    }
 
    Console->evaluate( "flushTextureCache();" );
 
    Control *content = m_canvas->getContentControl();
    GuiVehCustController *list = static_cast<GuiVehCustController *>( content->findControlWithTag( TagVehicleList ) );
    PlayerManager *pm = PlayerManager::get( manager );
    PlayerRep *entry = pm->findEntryById( manager->getId() );
 
    list->setServerLimits( g_ssMaxTechLevel, g_ssMaxMass, g_ssMaxCombatValue, g_ssTeamMassCap, g_ssTeamCombatCap );
    list->m_1e8 = true;
    list->updateVehicleStatsDisplay();
 
    if( entry && entry->vehicleBlobSize && entry->vehicleBlob )
    {
       list->replaceSlotVehicleObject( entry->vehicleBlobSize, entry->vehicleBlob, true );
       bool loaded = Console->getBoolVariable( "$Gui::LoadedSavedVehicle", true );
       list->m_1d5 = loaded;
    }
    else
    {
       const char *vehicle = Console->getVariable( "$client::Vehicle" );
       Console->setBoolVariable( "$Gui::LoadedSavedVehicle", true );
       if( vehicle && *vehicle )
          list->setDepotVehicle( vehicle );
    }
 
    if( !list->m_selectedSlotVehicle )
    {
       list->refreshVehicleListAndNotify();
       Console->setBoolVariable( "$Gui::LoadedSavedVehicle", true );
    }
 
    focusControlByTag( IDSTR_TAB_PLAYERINFO );
    list->refreshVehicleStatBars( g_ssTeamsEnabled );
 
    GuiButton *cancel = dynamic_cast<GuiButton *>( content->findControlWithTag( 0x1fbdd ) );
    Int32 cancelText = Console->getIntVariable( "Gui::WaitRoomCancelText", 0 );
    if( cancelText )
    {
       cancel->setText( SimTagDictionary::getString( manager, cancelText ) );
       if( cancelText == IDSTR_DISCONNECT )
       {
          cancel->position.set( 0xb2, 0x1b6 );
          cancel->extent.x = 0x86;
       }
       else
       {
          cancel->position.set( 0xbf, 0x1b6 );
          cancel->extent.x = 0x79;
       }
       m_canvas->getContentControl()->findControlWithTag( IDSTR_TAB_ADIM )->setVisible( cancelText != IDSTR_DISCONNECT );
    }
 
    GuiTabCtrl *tab = dynamic_cast<GuiTabCtrl *>( content->findControlWithTag( IDSTR_TAB_GAME_INFO ) );
    tab->setPanelFlagAndStamp( PlayerManager::get( manager )->shellLatch );
 
    char name[ 0x100 ];
    for( int i = 0; ; i++ )
    {
       sprintf( name, "$Gui::TransportActivateErr%d", i );
       const char *err = Console->getVariable( name );
       if( !err || !*err )
          break;
       Console->setVariable( "Dlg::Error", err );
       m_canvas->onMessage( 0, IDDLG_ERROR );
    }
    Console->evaluate( "deleteVariables(\"$Gui::TransportActivateErr*\");" );
 
    load();
    load( pm->gameInfo );
 }
 
 // 0x0053f410, 3784 B.  Builds the nine text panels once per screen: a GuiTextFormat each, under the holder at tag 0x22b7b with the panel at 0x22b7a
 // as the width source, then the vehicle chassis (panel 0), the weapons (panel 1) and the components (panels 2..8, split by the component's type bit)
 // as rows, each list sorted, each rendered through appendEnumTagText / appendFormattedTextTags.  A row's permission is dropped when the server caps
 // the tech level (ds:0x006cacd4) below the definition's.  EAX = this.  The nine panels are nine copies of the same tail, as shipped.
-// OPEN: 605 of 1012 (954 layout-blind).  Left: (1) the four setFont calls load m_text[ i ] into eax before the constants, we load it last;
-// forms tried: ->TextFormat::setFont, (*p).setFont, a cast, m_text typed TextFormat *, a local pointer, this->m_text, 152032L / (long) tags, 0L index (a
-// reduced copy of the function with only that loop gives the same order, so it is not the rest of the function; no volatile or odd construct here, unlike
-// processEvent where a volatile local caused the same symptom).  (2) the vehicle row's `allowed` read has the inline
-// operator[] index copy at [esp+0x14] in the original (the weapon and component rows get theirs unaided), and ours has no copy and a frame 4 bytes
-// short.  `bool allowed = (*defs)[ i ]->allowed; row.allowed = allowed;` reserves the slot (911/986) but is not the original's form (the slot holds
-// the index), so it was removed.  Review 2026-11-18: the original gives the vehicle row five index copies (+0x10..+0x20) and ours four;
-// the condition as early `continue`, nested ifs, `== false`, `!= 0`, and key/name order change nothing or lose.  The two-argument
-// getString( manager, tag ) lines up the rest of the row (616/985) but calls the wrong overload, so it is diagnostic only.
-// setFont: the cast, (Int32)/int( ) tags and *( m_text + i ) do not move the `this` load.  Tried != 0 (617/986), ?: , (UInt8), operator[] spelled out, the global by name, row.allowed typed bool.  (3) 0x5410a0/0x5410bc (Vector<SSWaitRoomRow> ctor/resize) are placed elsewhere.
-// OPEN (pass 2, opus): 631/1012 (970), frame 0x118 against 0x11c, unchanged.  Sweep d refused: `{ SSWaitRoomRow &sSWaitRoomRow = shieldRows[ i ]; appendFormattedTextTags( buf, sSWaitRoomRow ); }` as the shield loop's body gives 996/1006 only because the reference takes the missing 4-byte slot (the frame then agrees); the loop itself compiles worse (`mov; shl; lea; add` for the original's `lea; lea`), so it is a locator for the slot, not the form.  Sweep f refused on meaning: it moves `row.techLevel = ..; row.techMask = ..; rows.push_back( row );` under `if( row.allowed && g_ssMaxTechLevel )`, so a chassis that is not allowed or a server with no tech cap would not be listed at all (layout +0).
-// OPEN (pass 3, opus): 631/1012 (970).  `alloc --scratch` #66 (line 610's element load ECX against EAX, "a candidate") is
-// that slot: the original homes operator[]'s index (`mov [esp+S],ebx; .. mov ecx,[esp+S]; shl ecx,2`) already at line 610's
-// `(*defs)[ i ]->allowed`, ours first homes it at line 612 (one inline temporary fewer below the 31-entry cut).  Not worked:
-// budget; `alloc --against --solve --solve-budget 150` is the next step.
-// OPEN (pass 4, opus): 1006/1012 (1006), frame now the original's: `Int32 width = source->extent.x;` in the first loop (alone
-// 1006/1006; the sweep's `GuiTextFormat *text = m_text[ i ]; manager->addObject( text );` 939/1007, both 937/1005, `text` for
-// both addObject calls 928/998, `GuiTextFormat *text = new GuiTextFormat; m_text[ i ] = text;` 597/952 or 621/992).  Left:
-// width sits in EAX where the original has EDX (--scratch: every request agrees, so it is a candidate's colouring), and (1).
-// OPEN (pass 5, opus): 1006/1012 (1006), unchanged.  `--scratch`: #20 (`mov eax,[eax+0x1a4]`, width) is picked EAX NEW from a
-// round {EDX,ECX}: ours a candidate, the original's EDX is that round's next, a statement temporary; so `width` is the locator
-// of one more table entry (the frame), not the original's value.  `--against --solve --solve-budget 150` (81 entries): no
-// change improves (width ties a `<temp>` and was counted first; reranking it 1006 still).  The shapes climb (readlocal ..
... (223 more lines: git diff -W 080b395c6 584cab274 -- src/game/code/ssWaitRoomDelegate.cpp)
```

## 67. `ssAiUpdateMaintainRangeTask` 0x0042bc1c (src/game/code/aiManeuverFiring.cpp, 1768 bytes, was DIFF)

2026-12-02 15:37, merge 080b395c6.
- ssAiUpdateMaintainRangeTask matches: the post inside if( !latch ), no time store

```diff
@@ -3173,268 +3173,240 @@ void ssAiDispatchManeuverByType( void *t, UInt8 go )
 //---------------------------------------------------------------------------------------------
 // 0x0042bb08  computeBearingToTarget    261 B + 12 B pool, 81 instructions, bare `ret` at 0x0042bc0c.
 //
 // __fastcall, `this` in EAX, returns ST0.  The owner's forward row with z zeroed (an INTEGER store
 // at 0x0042bb34) against the direction to the target with z zeroed (0x0042bb79), the latter
 // normalised; a target straight above or below (x and y both == 0.0f) returns 0.0f.  The acos is
 // returned as the helper left it -- no `fstp` to a float slot between 0x0042bc00 and the `ret`.
 //---------------------------------------------------------------------------------------------
 // OPEN (pass 1, opus): 79/79 of 83 without the stand-in: the target-position copy into d goes through EBX in the
 // original, ECX in ours.  ssm alloc --solve: "no change of priorities improves: not allocation order"; --scratch: #10
 // `mov ecx,[edx]` "not explained by the round": ECX is busy in the original, i.e. op (ECX) stays alive past the copy --
 // a live-range difference, one mention of op after bearingSub3 with no code.  Tried (alone): the matched siblings'
 // form `Point3F d = <target>->transform.p; d -= *op;` (ssAiShouldEngageCurrentTarget, ssAiTargetFacesAwayFromOwner)
 // 57/72; `d = *p1Pos( target ); d -= *op;` 57/72; `Point3F d = *tp; d -= *op;` 57/72; `Point3F d = *tp - *op;` 40/69;
 // `d = *tp - *op;` 37/60; `Point3F d; d = <target>->transform.p; d -= *op;` 52/67; climb (readlocal..asgncond) 0 steps.
 // Left: what the original does with op after the subtraction (nothing in the bytes reads it).
 // OPEN (pass 2, opus): not a handle class: op lives in ECX in the original, and a class-typed local is always a memory
 // variable (homed, reloaded).
 // OPEN (1.004, opus): 1.004 0x0042cfb4: the same code: no evidence.
 //@WRITTEN 0x0042bb08 ssAiComputeBearingToTarget
 float ssAiComputeBearingToTarget( void *t )
 {
    Vehicle *owner = ssAiTaskOf( t )->profile.owner;
    float c;
    float clamped;
    SimMovement *mv = owner;
    TMat3F *m = &mv->transform;
    Point3F *op = &owner->transform.p;
 
    Point3F fwd;                                                   // [esp+0x08], 0x0042bb1d
    fwd.x = m->m[ 1 ][ 0 ];
    fwd.y = m->m[ 1 ][ 1 ];
    fwd.z = m->m[ 1 ][ 2 ];
    fwd.z = 0.0f;                                                  // 0x0042bb34
 
    Point3F *tp = &ssAiTaskOf( t )->targetBlock.target->transform.p;
    Point3F d;                                                     // [esp+0x14], 0x0042bb43
    bearingSub3( d, op, tp );                                      // 0x0042bb57 `fld ; fsubr`
    d.z = 0.0f;                                                    // 0x0042bb79
    // OPEN (pass 3, opus): colouring: the inline's p is op's copy in EAX while op stays in ECX through the d copy (EBX the copy temp): op is live past bearingSub3 in the original.  Tried in a grid: tp written in the argument, op written as &owner->transform.p in the argument, op const or through mv (79 at best, as now).
    // OPEN (stand-in removed 2026-12-02): `(void) op;` stood here and gave MATCH: a locator (one more counted use of op), not source.  Its note: the shipped code mentions op once more (ssm try --probe); no code.  Tried: (a) nested `if( d.x == 0.0f ) if( d.y == 0.0f )` (DIFF); (b) op is a local, not a receiver; (c) op inlined as &owner->transform.p or &mv->transform.p (DIFF)
 
    // 0x0042bb7d / 0x0042bb8c.  `fcomp 0.0f ; jne` twice -- ZF tests, TRUE WHEN UNORDERED.
    if( d.x == 0.0f && d.y == 0.0f )
       return 0.0f;                         // 0x0042bb9b
 
    m_Point3F_normalizef( &d );                                    // 0x0042bba8
 
    // 0x0042bbae.  `push ecx`(&fwd) then `push eax`(&d): d is argument one.
    c = m_asm_dot3( &d, &fwd );                              // 0x0042bbb8
    clamped = ( c >= 1.0f )
           ? 1.0f
           : ( ( c <= -1.0f ) ? -1.0f : c );                           // 0x0042bbc3 .. 0x0042bbf2
 
    return acos( (double) clamped );                                     // 0x0042bc00
 }
 
 //---------------------------------------------------------------------------------------------
 // 0x0042bc1c  updateMaintainRangeTask    1760 B + 8 B pool, 442 instructions, `ret 0x8` at 0x0042c2f9.
 //
 // __fastcall( EAX = this, DL = go -> [ebp-0x1] at 0x0042bc2a ), then nearRange at [ebp+0x0c] and
 // farRange at [ebp+0x08] (Borland pushes stack parameters left to right; the forwarder 0x0042c304
 // pushes 150.0f then 350.0f).  ECX is not read.
 //
 // THE STAGE SWITCH on +0xe8 is `sub 1 ; jb | je ; sub 2 ; je ; jmp` (0x0042bc33..0x0042bc47): stage 0
 // -> 0x0042bc4c, 1 -> 0x0042bf85, 3 -> 0x0042c1d5, anything else (2 included) -> the epilogue
 // 0x0042c2f3.  Three arms and the exit; the count closes.
 //
 // STAGE 0's OUT-OF-RANGE ARM FALLS INTO STAGE 1: 0x0042bf60 writes four fields and runs on into
 // 0x0042bf85 with no jump.  Reproduced as a case fall-through.
 //---------------------------------------------------------------------------------------------
-// OPEN: second pass on the 0x14 message: the original is `new SimMessageEvent; message = 0x14; address.set( owner )` as a nested inline (slots
-// OPEN: [ebp-0x14] event, [ebp-0x1c] address, [ebp-0x20] owner; the owner is re-read from [task+0xc] after the message store) and then [manager+0x54]
-// OPEN: (postCurrentEvent( event ), not the ( obj, event ) overload, which is slot 0x50).  SimMessageEvent::post( owner, 0x14 ) loads the owner
-// OPEN: before the new (layout 419, exact -99); owner->postCurrentEvent( ev ) is a virtual call; manager->postCurrentEvent( owner, ev ) calls slot 0x50.
-// OPEN: 374 of 445 (size 1768 = the original's).  Stage 1's `go` arm: the original reads the +0x178 payload into eax
-// before the event's stores and keeps no copy; ours spills it ([ebp-0x1c]) and the zero registers (ecx/eax/edx) differ.
-// ssm try: --probe; named event local; named payload local; Int32() cast on the payload.  `ev->time = 0` in the
-// SimMessageEvent arm is a guess that reproduces the original's extra store (+3, size exact).
-// OPEN (pass 2, opus): --flow: `only ours: CALL $bnew( 0x24 ) + 0xc`: the original never stores ev->time; its third store is
-// address.set's managerId through the slotted `&ev->address` (`mov edx,[slot]; mov [edx+0x8],0`).  Without `ev->time = 0;`
-// 371/445 (415 layout), 1760 bytes: the 8 missing bytes are the nested inline's slots (ev, &ev->address, owner), so the
-// set( owner ) sits one inline deeper than ours: something like an inline SimObject::postCurrentEvent( ev ) that sets the
-// address and calls manager's slot 0x54; our simBase.h has that one virtual.  Not tried: such a header form.
-// OPEN (pass 3, opus): 374/445 (415).  `alloc --scratch` #40 is address.set's owner load (ECX against EAX), i.e. the same
-// nested-inline place.  Re-measured: `SimMessageEvent::post( owner, 0x14 )` 275/419 (1732 B), `owner->postCurrentEvent( ev )`
-// 282/431 (1720 B, the virtual), `manager->postCurrentEvent( owner, ev )` 302/425 (slot 0x50 with `mov cl,1`).  The header
-// form (a non-virtual SimObject inline) is still untried: simBase.h is shared and SimObject's slot is used elsewhere.
-// OPEN (pass 4, opus): 374/445 (415), unchanged.  `--frame`: the original homes `ev` itself at [ebp-0x14] (its first use
-// `mov [ebp-0x14],ecx` at the new's join), the new's <temp> at [ebp-0x18], address.set's `this` and `obj` at -0x1c/-0x20;
-// ours keeps ev in EAX (a candidate) and has the new's <temp> (#33 of 50) at -0x14.  So in the original ev is no register
-// candidate (below the cut, or evicted), and the 8 bytes the `ev->time = 0;` guess stands in for are those reloads.  Tried:
-// `SimMessageEvent *ev; ev = new SimMessageEvent;` (the same code), without `ev->time = 0;` (371/415, 1760 B).  Tried in
-// Tribes: simBase.h's SimObject::postCurrentEvent( ev ) is `manager->postCurrentEvent( this, ev )` (slot 0x50), not it.
-// OPEN (pass 5, opus): 374/445 (415), not compiled this pass.  Read again at 0x0042bdca..0x0042be58: ev at [ebp-0x14] is
-// stored once at the new's join and reloaded for each use, address.set's `this` and `obj` homed, and the owner re-read from
-// [ebx+0xc] for the set and for the manager: no inline with an owner parameter (its copy would be read from a slot), so
-// the source is ours without `ev->time = 0;` with ev, the new's <temp> and set's two parameters all below the 31-entry cut
-// (50 entries): the original has more entries above them, not another statement here.
-// OPEN (sweep j, 2026-12-02): `if( !latch ) { latch = 1; .. post; } break;` for `if( latch ) break; ..` gives 394/445 (422)
-// but 1780 bytes against the original's 1768 that ours has now (ev in a register, the ctor's address pointer homed: the
-// reverse of the original): not kept.  Not yet worked with `alloc --table` / `--rewrite`.
+// THE LATCHED MESSAGE (0x0042bdb5): the event, its address and set()'s two parameters are homed: the post sits inside
+// `if( !latch ) { .. }`, whose halving puts ev and set()'s owner below the 31-entry cut (no `ev->time` store: the third
+// store is set()'s managerId).
 //@WRITTEN 0x0042bc1c ssAiUpdateMaintainRangeTask
 void ssAiUpdateMaintainRangeTask( void *t, UInt8 go, float nearRange, float farRange )
 {
    switch( ssAiTaskOf( t )->stateBlock.subState )
    {
       case 0:                                                     // 0x0042bc4c
       {
          // 0x0042bc5e.  Owner to target, less +0x74.
          float dist = m_distf( ssAiTaskOf( t )->profile.owner->transform.p,
                                ssAiTaskOf( t )->targetBlock.target->transform.p );   // 0x0042bc93, [ebp-0x8]
          dist -= ssAiTaskOf( t )->nav.arriveRadius;                // 0x0042bc9c `fld ; fsubr`
 
          // In range: an artillery piece within its primary part's reach, or between the two bounds.
          Vehicle *owner = ssAiTaskOf( t )->profile.owner;          // 0x0042bca5
... (161 more lines: git diff -W bdc2e35d4 080b395c6 -- src/game/code/aiManeuverFiring.cpp)
```

## 68. `Vehicle::buildScopeAndCameraInfo` 0x0046f708 (src/game/code/ssVehicleModule.cpp, 3420 bytes, was DIFF)

2026-12-02 14:30, merge bdc2e35d4.
- buildScopeAndCameraInfo matches from the sweep's nested gate; sweep j filed

```diff
@@ -5293,241 +5293,220 @@ static inline bool ssScTeamsHostile( UInt8 aMask, UInt8 bMask )
 //---------------------------------------------------------------------------------------------
 static inline ForceScopeHandler *ssFindForceScope( SimManager *m )
 {
    ForceScopeHandler *h = (ForceScopeHandler *) m->findObject( SimForceScopeHandlerId );
    return h;
 }
 
-// OPEN: 734 of 805 (741 layout-blind).  The near and effects loops share ONE iterator `it` (734 from 673: that is what puts
-// the effects loop's o in esi as shipped).  Left: ebx and esi swapped over the whole function: the shipped code keeps
-// `this` in esi and the force loop's i / the shared iterator / the PM loop's iterator in ebx; ours gives `this` ebx.
-// 2026-11-24 also tried: ++it for every loop, (void) this at the end or in the one-shot loop (-65), --probe (no hit).
-// Earlier notes: the shipped code keeps `this` in esi, gm in edi, the force loop's i and the near/PM/effects loops'
-// iterators in ebx, o/vec in ebp; ours puts i in esi and `this` in ebx, and in the near loop o in ebx, it in ebp.  Tried with
-// ssm try: --probe ( `(void) this;` at the end gives this = esi, 665/777, but it keeps `this` live through the effects loop
-// and spills that loop's iterator, +4 frame ); `(void) x;` mid-function does nothing; hoisting i, it, o (either order) to
-// the top; Int32/UInt32 i; while vs for; ++i; o/mo spellings; SimSetIterator argument forms (the original loads
-// [this+0x44] before the lea of the iterator, ours after).  Fixed here: PlayerManager::get( getManager() ) (frame size).
-// OPEN (pass 2, opus): 800/805 (804).  The solve's "o must rank below it: 5.01 too heavy" was the effects loop's else arm
-// reading o three times: `Vehicle *v = (Vehicle *) o;` there (737 -> 800; `*it` for one of its o's also 800, not kept).
-// Left: (1) the edit-mode SimSetIterator's `lea eax` before `mov edx,[esi+0x44]` (`it( manager )` same), (2) the force
-// loop's ssFindForceScope homes: the original's getManager() value at [esp+0x14] before the result at [esp+0x18], ours
-// the other way (`&ssFindForceScope( getManager() )->objects` straight into vec: 473/800).  Not tried: the inline's body.
-// OPEN (pass 3, opus): 804/805 (804).  (2) fixed: the inline names findObject's result (`h`) and vec takes it with no
-// `fsh` local (alone 473 either way; together 804; static_cast or dynamic_cast in the inline instead 473/727).  `--frame`
-// was the guide: m's home before the result's.  Left: (1) only, one instruction: `lea eax,[esp+0x10c]` before `mov
-// edx,[esi+0x44]` (emitted that way, -O-S); `it( (SimSet *) getManager() )`, `it( (SimSet *) manager )`, `it =
-// getManager()`, `it++`, the iterator declared before the `for` give the same output: the scheduler's carried state
-// suspected (the window starts after the `je` on gSSEditEventState), not reachable from source.
-// OPEN (pass 4, opus): 804/805.  `--frame`: "the frames agree slot by slot (436 bytes)": the round's verdict (a 4-byte home
-// between hostiles and fsh) is gone with pass 3's fix.  Tried: the edit-mode loop as a static inline `ssScopeEverything(
-// SimManager *m, Net::GhostManager *gm )` called with getManager() (369/728).
 //@WRITTEN 0x0046f708 Vehicle::buildScopeAndCameraInfo
 void Vehicle::buildScopeAndCameraInfo( Net::GhostManager *gm, CameraInfo *cam )
 {
    // [self+0x44] is re-read at every use, as shipped (0x0046f71e, 0x0046f7a0, 0x0046f8d2, 0x0046fd2d).
    SimContainer *root = (SimContainer *) getManager()->findObject( SimRootContainerId );   // 0x0046f723 (7)
    gSsScopeFrame++;                                                      // 0x0046f72a
 
    cam->pos = transform.p;              // 0x0046f733..0x0046f74b
    Point3F fwd;
    getForwardVector( &fwd );                                              // 0x0046f759 vtbl+0x120
    cam->orientation = fwd;                                               // 0x0046f762..0x0046f77d
    cam->camera = this;                                  // 0x0046f785
    cam->fov    = updateScopeRangeExtents();                      // 0x0046f787 -> [cam+0x1c]
 
    //---- THE EDIT-MODE ARM: everything ghostable, 0x0046f79a .. 0x0046f8aa ---------------------
    if( gSSEditEventState )                                           // ds:0x006d9270
    {
       for( SimSetIterator it( getManager() ); *it; ++it )
       {
          SimNetObject *o = dynamic_cast< SimNetObject * >( *it );        // 0x0046f7f7
          if( !o || !ssScEligible( o ) )                                  // 0x0046f803 / 0x0046f82c
             continue;
          gm->objectInScope( o );                                         // 0x0046f832
          if( o->getType() & SimVehicleObjectType )                                      // 0x0046f84c  test dh,0x2
          {
             ssScVehicle( o )->scopeFrameStamp = gSsScopeFrame;                  // 0x0046f857
          }
       }
       return;                                                            // 0x0046f8aa
    }
 
    gm->objectInScope( this );                           // 0x0046f8b3
    scopeFrameStamp = gSsScopeFrame;                                    // 0x0046f8c0
    Int32 hostiles = 0;                                                   // [esp+0x10]
 
    //---- THE FORCE-SCOPE LIST, 0x0046f8ca .. 0x0046f9c2 -----------------------------------------
    // manager->findObject( 0x289 ) = ForceScopeHandler, this tree's SimForceScopeHandlerId (649 --
    // the same number; ssServerObjects.h).  Its +0x4c vector is read raw: the count [+0x4c] is
    // re-read every pass (0x0046f9bd) and the array [+0x58] at every use (0x0046f8f3, 0x0046f906).
    {
       VectorPtr<SimNetObject *> *vec = &ssFindForceScope( getManager() )->objects;   // 0x0046f8dc
       // (the shipped code has no null test: an absent handler faults at 0x0046f8e7)
       for( Int32 i = 0; i < vec->size(); i++ )                       // 0x0046f9bd
       {
          gm->objectInScope( (*vec)[ i ] );                               // 0x0046f8ff
          if( (*vec)[ i ]->getType() & SimVehicleObjectType )                            // 0x0046f904..0x0046f9b8
          {
             Vehicle *sv_ = (Vehicle *) (*vec)[ i ];
             sv_->scopeFrameStamp = gSsScopeFrame;
-            if( !gCampaignRoster.saveGameLoaded && sv_ != this && ssScTeamsHostile( sv_->teamMask, teamMask ) )
-               hostiles++;
+            if( !gCampaignRoster.saveGameLoaded && sv_ != this )
+            {
+               if( ssScTeamsHostile( sv_->teamMask, teamMask ) )
+                  hostiles++;
+            }
          }
       }
    }
 
    //---- THE NEAR QUERY, 0x0046f9c8 .. 0x0046fd0e -----------------------------------------------
    // radius 1200.0f (ds:0x00470450) normally, 3000.0f (ds:0x00470454) when a save game is loaded
    // or a demo plays back (ds:0x00765810 / SimGame::isPlayback ds:0x00704690); type mask 0x4200.
    const bool live = !( gCampaignRoster.saveGameLoaded || SimGame::isPlayback );         // [esp+0x32]
    const float half = live ? 1200.0f : 3000.0f;
    const Point3F ext( half, half, half );
    SimContainerQuery q;
    q.id     = 0;                                                         // [esp+0x128]
    q.type   = (UInt32) -1;                                               // [esp+0x12c]
    q.mask   = 0x4200;                                                    // [esp+0x130]
    q.detail = 0;                                                         // [esp+0x134]
    q.box.fMin = transform.p;  q.box.fMin -= ext;    // 0x0046fa8a..0x0046fac2
    q.box.fMax = transform.p;  q.box.fMax += ext;    // 0x0046faf7..0x0046fb2f
    SimContainerList list;                                                // 0x0046fb36
    root->findIntersections( q, &list );                               // 0x0046fb4f vtbl+0x8c
    // THE DISTANCE GATE applies only when [esp+0x32] is CLEAR (0x0046fba2 `jne` straight to the
    // scope call when set): | self.pos - o.pos |^2 against the LOCAL [esp+0x44] = 0x49afc800 =
    // 1200^2 (stored at 0x0046fb55, compared at 0x0046fc34), else only an object with type bit
    // 0x2000000.  The list is walked by pointer, the end re-computed every pass (0x0046fcf9).
    float maxD2 = 1440000.0f;                                             // [esp+0x44]
    SimContainer **it;
    for( it = list.begin(); it != list.end(); it++ )       // 0x0046fcf6 / 0x0046fd0e
    {
       SimContainer *o = *it;                                             // 0x0046fb69
       if( !ssScEligible( o ) )                                           // 0x0046fb92
          continue;
       Vehicle *mo = (Vehicle *) o;                     // [esp+0x48], spilled
       if( !live )                                                        // 0x0046fba2
... (127 more lines: git diff -W a5cf30700 bdc2e35d4 -- src/game/code/ssVehicleModule.cpp)
```

## 69. `SimGui::ProfileDelegate::onMessage` 0x00532a64 (src/game/code/ssCampaignScreen.cpp, 1165 bytes, was DIFF)

2026-12-02 12:40, merge ab9506b3f.
- ProfileDelegate::onMessage matches: a combo local, one blank-skip pointer

```diff
@@ -133,168 +133,149 @@ static DWORD gCampaignScreenTabs[ 2 ] = { ProfileDelegate::TagFaceTab, ProfileDe
 //@WRITTEN 0x00532a18 SimGui::ProfileDelegate::selectCampaignScreenTab
 void ProfileDelegate::selectCampaignScreenTab( DWORD tag )
 {
    for( Int32 i = 0; i < 2; i++ )
       m_canvas->getContentControl()->findControlWithTag( gCampaignScreenTabs[ i ] )->setVisible( tag == gCampaignScreenTabs[ i ] );
    m_canvas->rebuildTabList();
 }
 
-// OPEN: 348/357 layout. In the TagFacePicker arm the original keeps `preview` in esi, ours spills it; faceTab/logoTab inlined into one condition: worse. Jump table order is right (cases in source order).
-// The original's frame is 4 smaller (only the TagLogoPicker preview has a slot).  Also tried: the arm nested under `if( a || b )`,
-// nested ifs, `break` for the return, picker/preview order, a cell local; no `list` local, `cybridKey` assigned apart: no gain.
-// Round 77: --probe (nothing above -3).
-// OPEN (pass 2, opus): the blank-skipping pointers `c` and `d` are the original's: indexed forms (`for( Int32 i = 0; squad[ i ];
-// i++ ) if( squad[ i ] != ' ' )`, `squad[ i++ ]`, the same for name, alone and as a grid) all 321-328 against 348.
-// OPEN (pass 3, opus): 308/357 (348), unchanged.  `ssm alloc` (40 entries, 31 take part): the TagFacePicker arm's `preview`
-// is #31 (0.22) and the TagLogoPicker arm's #32, both cut; the original has the first in EBX and homes only the second, so it
-// has one entry fewer weighing >= 0.22 above them (#21..#30 weigh 0.29: list, the two arms' faceTab/logoTab, facePreview,
-// logoPreview, nameEdit, squadEdit, combo).  Tried: no `list` local (307/348, 1161 B), `campaign` read without `combo`
-// (275/326), both (266/324).  Untried: the StartNewGame arm's preview/edit locals one at a time, faceTab/logoTab per arm.
-// OPEN (pass 4, opus): 308/357 (348), unchanged; `alloc --frame`: preview below the cut (#31 of 40), the original's in EBX.
-// Tried (each alone): the StartNewGame arm's `combo` as `GuiTextList *list = ..->getContentTextList()` (307/347);
-// faceTab/logoTab as `Control *` (same code); the TagLogoPicker arm's two tab lookups in the condition, no locals (274/343);
-// the face picker arm's preview lookup in the call, no local (301/343); `if( ( selected = list->getSelectedText() ) == 0 )`
-// (280/342).  The jump table's bytes differ only by the arms' addresses (--class: the same case-to-arm mapping).
-// OPEN (colouring pass, opus, 2026-12-02): alloc --against: the named candidates agree but for the arm-local picker copies (the original has picker in EBX in two arms, ours ESI); not worked further.
-// OPEN (the cut, 2026-12-02): 40 entries; the first `preview` (#31, 0.219) is one place below the cut behind a tie group
-// at 0.289 (faceTab, logoTab x2, facePreview, logoPreview, nameEdit, squadEdit, combo, in declaration order): the shipped
-// table has one entry fewer above it.  Tried: `list` and/or `combo` not named (-1..-42).
 //@WRITTEN 0x00532a64 SimGui::ProfileDelegate::onMessage
 DWORD ProfileDelegate::onMessage( SimObject *sender, DWORD msg )
 {
    Control *content = m_canvas->getContentControl();
    switch( msg )
    {
       case TagCampaignCombo:
       {
-         GuiTextList *list = static_cast<GuiComboBox *>( content->findControlWithTag( TagCampaignCombo ) )->getContentTextList();
-         const char *selected = list->getSelectedText();
+         GuiComboBox *combo = static_cast<GuiComboBox *>( content->findControlWithTag( TagCampaignCombo ) );
+         const char *selected = combo->getContentTextList()->getSelectedText();
          if( !selected )
             return msg;
          const char *cybridKey = SimTagDictionary::getString( IDADN_CAMPAIGN_SORT_KEY_CYBRID );
          bool twoColumn = strnicmp( selected, cybridKey, strlen( cybridKey ) ) != 0;
          static_cast<GuiProfilePack *>( content->findControlWithTag( TagFacePicker ) )->setTwoColumnMode( twoColumn );
          static_cast<GuiProfilePack *>( content->findControlWithTag( TagLogoPicker ) )->setTwoColumnMode( twoColumn );
          return msg;
       }
       case TagFacePreview:
       {
          selectCampaignScreenTab( TagFaceTab );
          GuiProfilePack *picker = static_cast<GuiProfilePack *>( content->findControlWithTag( TagFacePicker ) );
          GuiButton *preview = static_cast<GuiButton *>( content->findControlWithTag( TagFacePreview ) );
          if( preview->getControlBitmapName() )
             picker->selectCellByName( preview->getControlBitmapName() );
          else if( picker->getSelectedCellName() )
             preview->setControlBitmapByName( picker->getSelectedCellName(), 0, 0 );
          return msg;
       }
       case TagLogoPreview:
       {
          selectCampaignScreenTab( TagLogoTab );
          GuiProfilePack *picker = static_cast<GuiProfilePack *>( content->findControlWithTag( TagLogoPicker ) );
          GuiButton *preview = static_cast<GuiButton *>( content->findControlWithTag( TagLogoPreview ) );
          if( preview->getControlBitmapName() )
             picker->selectCellByName( preview->getControlBitmapName() );
          else if( picker->getSelectedCellName() )
             preview->setControlBitmapByName( picker->getSelectedCellName(), CAMPAIGN_LOGO_PREVIEW_SIZE, CAMPAIGN_LOGO_PREVIEW_SIZE );
          return msg;
       }
       case TagFacePicker:
       {
          GuiButton *faceTab = static_cast<GuiButton *>( content->findControlWithTag( TagFaceTab ) );
          GuiButton *logoTab = static_cast<GuiButton *>( content->findControlWithTag( TagLogoTab ) );
          if( !faceTab->isVisible() && !logoTab->isVisible() )
             return msg;
          GuiProfilePack *picker = static_cast<GuiProfilePack *>( content->findControlWithTag( TagFacePicker ) );
          GuiButton *preview = static_cast<GuiButton *>( content->findControlWithTag( TagFacePreview ) );
          if( picker->getSelectedCellName() )
             preview->setControlBitmapByName( picker->getSelectedCellName(), 0, 0 );
          return msg;
       }
       case TagLogoPicker:
       {
          GuiButton *faceTab = static_cast<GuiButton *>( content->findControlWithTag( TagFaceTab ) );
          GuiButton *logoTab = static_cast<GuiButton *>( content->findControlWithTag( TagLogoTab ) );
          if( !faceTab->isVisible() && !logoTab->isVisible() )
             return msg;
          GuiProfilePack *picker = static_cast<GuiProfilePack *>( content->findControlWithTag( TagLogoPicker ) );
          GuiButton *preview = static_cast<GuiButton *>( content->findControlWithTag( TagLogoPreview ) );
          if( picker->getSelectedCellName() )
             preview->setControlBitmapByName( picker->getSelectedCellName(), CAMPAIGN_LOGO_PREVIEW_SIZE, CAMPAIGN_LOGO_PREVIEW_SIZE );
          return msg;
       }
       case TagStartNewGame:
       {
          GuiButton *facePreview = static_cast<GuiButton *>( content->findControlWithTag( TagFacePreview ) );
          GuiButton *logoPreview = static_cast<GuiButton *>( content->findControlWithTag( TagLogoPreview ) );
          TextEdit *nameEdit = static_cast<TextEdit *>( content->findControlWithTag( TagNameEdit ) );
          TextEdit *squadEdit = static_cast<TextEdit *>( content->findControlWithTag( TagSquadNameEdit ) );
          GuiComboBox *combo = static_cast<GuiComboBox *>( content->findControlWithTag( TagCampaignCombo ) );
          const char *faceName = facePreview->getControlBitmapName();
          const char *logoName = logoPreview->getControlBitmapName();
          const char *campaign = combo->getContentTextList()->getSelectedText();
          char name[ 256 ];
          char squad[ 256 ];
          char faceBuffer[ 256 ];
          char logoBuffer[ 256 ];
          nameEdit->getText( name );
          squadEdit->getText( squad );
 
          Int32 error = 0;
          if( !campaign )
             error = IDSTR_ERROR_CAMPAIGN_REQUIRED;
          if( !logoName )
             error = IDSTR_ERROR_LOGO_REQUIRED;
          if( !faceName )
             error = IDSTR_ERROR_FACE_REQUIRED;
          bool squadHasText = false;
... (54 more lines: git diff -W 010235807 ab9506b3f -- src/game/code/ssCampaignScreen.cpp)
```

## 70. `ssParseSquadOrder` 0x004ab52c (src/game/code/ssSquadCommand.cpp, 8115 bytes, was DIFF)

2026-12-02 11:54, merge 010235807.
- ssParseSquadOrder: MATCH, Attack and Guard work inside their target tests

```diff
@@ -188,366 +188,354 @@ void ssPushOrClearOwnerIds( Vehicle *vehicle, unsigned int id ); // 0x0047b4cc,
 //---------------------------------------------------------------------------------------------
 // 0x004ab48c resolveLocalPlayerSquadObject (159 B): id -1 or no saved game -> 0; the server
 // manager; "PlayerSquad\player" (ds:0x006dcb5c) cast to Vehicle; its [+0x2f8] -> +0x4c -> +0x9e0
 // ghost manager resolves the id (0x006833e4); a removed object (flags +0x10 & 3) -> 0.
 //---------------------------------------------------------------------------------------------
 //@WRITTEN 0x004ab48c ssResolveLocalPlayerSquadObject
 static SimObject *ssResolveLocalPlayerSquadObject( Int32 id )
 {
    if( id == -1 || !gCampaignRoster.saveGameLoaded )                                 // 0x004ab491 / 0x004ab496
       return 0;
    SimManager *mgr = SimGame::get()->getManager( SimGame::SERVER );   // 0x004ab4b0, edx = 1
    if( mgr == 0 )
       return 0;
    Vehicle *v = dynamic_cast<Vehicle *>( mgr->findObject( "PlayerSquad\\player" ) );   // 0x004ab4e5
    if( v == 0 )
       return 0;
    SimNetObject *t = v->ownerPsc->getOwner()->getGhostManager()->resolveGhostParent( id );   // 0x004ab506
    if( t == 0 || t->isRemoved() )                                     // 0x004ab50b / 0x004ab50f
       return 0;
    return t;
 }
 
-// OPEN (pass 2, opus): 813/1863 (1575): sweep d's two Formation/Rotation `if( ( leaderSet = dynamic_cast<SimSet *>( primary ) ) != 0 )` kept, and FlyThrough's flag as `( argv[ 3 ][ 0 ] == '1' || argv[ 3 ][ 0 ] == 't' || argv[ 3 ][ 0 ] == 'T' )` with no `c` local (exact +24, layout +0).  Refused: the sweep's mixed `argv[ 3 ][ 0 ] == '1' || argv[ 3 ][ 0 ] == 't' || c == 'T'` (1586, the same value read three ways; nothing runs between the reads, so the meaning holds, but it is no one's text), `Int32 speed;` declared before the first test with `speed = 0;` in its case (1599 layout but exact 813 -> 781: the frame moves away), the same assignment in condition for FlyThrough's pSet (-2).
-// OPEN: 1549 of 1863 layout-blind; frame 28 B larger and 98 B more code than the original. Sites differ in whether the by-value `speak` argument is spilled to a stack slot ([ebp-0x41] copy in the original at the pSet-loop `none ? 0 : id` site and the tSet loops, none at the Clear site) and in which arm reuses ebx (primary is dead after the pSet loop, the original puts the tSet iterator in ebx there). Tried: `none ? 0 : id` as `!none ? id : 0` and `target ? id : 0` at the first site.
-// OPEN (pass 3, opus): 815/1863 (1577): chain g's `primary == target` and Formation's `if( ( v = dynamic_cast<Vehicle *>( first ) ) != 0 )`
-// kept (+1 each).  Refused: one function-level `bool on;` for the two flag cases (1599 layout but exact 813 -> 783: the frame moves away).
-// OPEN (pass 4, opus): 815/1863 (1577), not compiled this pass.  `--frame` (yesterday's table): ours has five records more
-// before the Attack arm's last tSet loop (line ~303): the pSet loop's ssPostSquadOrder <temp>, `q`, the loop's end() <temp>
-// and two post <temp>s.  Read at 0x004abbf4: that loop homes &tSet->objectList at [ebp-0x58] and q at [ebp-0x54] (start
-// `array + size * 4 - 4`), then the inlined post's by-value parameters (speak -0x59, primary -0x60, code -0x64, id -0x68)
-// and its event at -0x340: every one homed, so the original's table at that point is past the cut.  Not reached: a form.
-// OPEN (pass 5, opus): frame 2064/2048 (was 2076), 798/1863 (1609).  Put right: Guard's `Point3F p( atof( .. ), atof( .. ),
-// atof( .. ) )` (the ctor's three float homes, no x/y/z locals: 12 bytes), Formation/Rotation's `dynamic_cast<Vehicle *>(
-// (*leaderSet)[ 0 ] )` (operator[]'s temp after v, as shipped), Formation's no-name post in the `else` of `if( argc > 3 )`
-// (its four parameter homes before target's: +31 layout), `break;` after Guard's block (the shipped dead jmp).  The pass-4
-// "five records more" verdict is a mispairing: the ORIGINAL has more homes in Attack (295's post: speak -0x41, to -0x48,
-// code -0x4c, id -0x50; 304's: q -0x54, &objectList -0x58, -0x59..-0x68), ours keeps them in registers, and in Speed's
-// loop it is the reverse (the original's post arguments in registers, ours homed).  The allocator's table has a tie group
-// at 0.41 (#19..#4x, the in-loop post parameters): which of them make the 31 is the tie order, so the arms swap.  Not
-// reached: what weighs the shipped Attack posts lower (or Speed's higher).
+// MATCH (2026-12-02): the cut.  The in-loop post parameters tie at one weight and enter the 31-entry table in
+// loop-pass order (reference/BCC32-ALLOCATOR.md, "Large functions"); the shipped Attack and Guard object arms keep
+// their work inside `if( target != 0 || none )` / `if( target != 0 )` (one halving more), so Speed's loop posts get the
+// registers and Attack's are homed.  Then Rotation's `( v = dynamic_cast .. ) != 0` and FlyThrough's `char c`.
 //@WRITTEN 0x004ab52c ssParseSquadOrder
 void ssParseSquadOrder( CMDConsole *console, int argc, const char *argv[], bool squadMate )
 {
    SimManager *mgr = SimGame::get()->getManager( SimGame::SERVER );   // 0x004ab54a, getManager(1)
    SimObject  *primary = mgr->findObject( argv[ 1 ] );                // 0x004ab55a, vtbl+0x6c
    if( primary == 0 || primary == (SimObject *) mgr )                 // 0x004ab561, 0x004ab56c
       return;
 
    const UInt32 code  = (UInt32) ssLookupSquadCommandByName( argv[ 2 ] );   // 0x004ab575
 
    switch( code )
    {
    //------------------------------------------------------------------------------------------
    case SquadCommandClear:                                            // 0x004ab645  Clear
    {
       SimSet *pSet = dynamic_cast<SimSet *>( primary );               // 0x004ab65d
       if( pSet != 0 )
       {
          for( SimSetIterator itr( pSet ); *itr; ++itr )               // 0x004ab67c .. 0x004ab764
             ssPostSquadOrder( squadMate, *itr, code, 0, 0, 0 );           // 0x004ab72c
          return;
       }
       ssPostSquadOrder( squadMate, primary, code, 0, 0, 0 );              // 0x004ab807
       return;
    }
 
    //------------------------------------------------------------------------------------------
    case SquadCommandAttack:                                           // 0x004ab80f  Attack
    {
       SimObject *target = 0;                                          // [ebp-0x20]
       bool       none   = false;                                      // [ebp-0x21]
       if( squadMate )                                                 // 0x004ab81b
       {
          target = ssResolveLocalPlayerSquadObject( atoi( argv[ 3 ] ) );   // 0x004ab82d / 0x004ab833
          if( target != 0 )                                            // 0x004ab83e
          {
             Vehicle *v = dynamic_cast<Vehicle *>( target );           // 0x004ab867
             if( v != 0 )
             {
                // 0x004ab879 .. 0x004ab8b9: the team-hostility test, inlined (bitMaskToIndex and
                // the ds:0x0073602c row), on the PRIMARY's and the target vehicle's +0x428 masks.
                if( !ssTeamsHostile( ( (Vehicle *) primary )->teamMask, v->teamMask ) )                               // the inline predicate: 0x004ab8b9 materialises its bool, 0x004ab8bb tests it
                {
                   ( (Vehicle *) primary )->maybePostRandomChatMessage( 0x24, 2, 1.0f, 2.0f, 0 );   // 0x004ab8d5
                   return;
                }
             }
             ( (Vehicle *) primary )->maybePostRandomChatMessage( 6, 2, 1.0f, 2.0f, 0 );          // 0x004ab8f7
          }
          else
             ( (Vehicle *) primary )->maybePostRandomChatMessage( 0x24, 2, 1.0f, 2.0f, 0 );       // 0x004ab916
       }
       else if( strcmp( argv[ 3 ], "0" ) == 0 )                        // 0x004ab91d, ds:0x006dcb6f
          none = true;
       else
          target = mgr->findObject( argv[ 3 ] );                       // 0x004ab951, vtbl+0x6c
 
       if( primary == target && primary->getGroup() != target )   // 0x004ab95a
          return;
-      if( target == 0 && !none )                                      // 0x004ab96f
-         return;
-
-      SimSet *pSet = dynamic_cast<SimSet *>( primary );               // 0x004ab996
-      SimSet *tSet = dynamic_cast<SimSet *>( target );                // 0x004ab9c2
-
-      if( pSet != 0 )                                                 // 0x004ab9d1
+      if( target != 0 || none )                                       // 0x004ab96f
       {
-         for( SimSetIterator itr( pSet ); *itr; ++itr )               // 0x004ab9e0 .. 0x004abbdc
+         SimSet *pSet = dynamic_cast<SimSet *>( primary );               // 0x004ab996
+         SimSet *tSet = dynamic_cast<SimSet *>( target );                // 0x004ab9c2
+
+         if( pSet != 0 )                                                 // 0x004ab9d1
          {
-            if( tSet != 0 )                                           // 0x004ab9ea
... (290 more lines: git diff -W 5639db41c 010235807 -- src/game/code/ssSquadCommand.cpp)
```

## 71. `ssRecordPacketEvent` 0x0041b720 (src/game/code/FearPlayerPSC.cpp, 66 bytes, was DIFF)

2026-12-02 09:25, merge 5a81c2c96.
- ssRecordPacketEvent: a DWORD tag from the classify call homes object: MATCH

```diff
@@ -698,61 +698,43 @@ bool PlayerPacketStreamClient::recordTickToStream(const SimEvent *)    // the ev
 //---------------------------------------------------------------------------------------------
 //@WRITTEN 0x0041b6cc PlayerPacketStreamClient::recordChatEventToDemo
 void PlayerPacketStreamClient::recordChatEventToDemo( const ChatEvent *event )
 {
    if( isServer || getOwner()->getStreamMode() != Net::PacketStream::RecordMode
        || !demoRecordPending )
       return;
 
    StreamIO *stream = getOwner()->getRecorderStream( this );
    UInt8 tag = SS_CHAT_DEMO_RECORD_TAG;
    stream->write( sizeof( tag ), &tag );
    event->packDemoRecord( stream );
 }
 
 // 0x0041b720 recordPacketEvent, 66 B.  tag = classify( psc, obj ) ; 0 -> NULL ;
 // stream = [psc+0x4c]->getRecorderStream( psc, -1 ) (0x00681078, Net::PacketStream's, the tree's
 // member) ; stream->write( 1, &tag byte ) ; return stream.
-// OPEN: 26 of 30.  The original homes both parameters in esi/ebx before the call (`mov esi,edx; mov ebx,eax; mov edx,esi; mov eax,ebx`),
-// i.e. the object pointer is live across the call; ours keeps it in edx (62 bytes) or shuffles (66).  Tried: typed parameters, locals in
-// either order, no locals, an inline wrapper around classify, a PlayerPacketStreamClient member, (void) uses of p and o, --probe.
-// OPEN (pass 2, opus): 26 of 30 (layout 26); the byte now goes through StreamIO::write( UInt8 ) as Tribes writes it (same code).
-// The original gives the object ESI and tag ESI after it (o is dead at the call, yet homed); typed parameters
-// `( PlayerPacketStreamClient *p, SimObject *o )` or `( p, void *object )` keep o in EDX (28 layout, 62 bytes).  Tried also:
-// `Int32 tag; if( ( tag = .. ) == 0 )`, the o local declared before p, `stream = 0; if( tag != 0 ) {..}`, getRecorderStream( p, 0xFFFFFFFF ),
-// `!tag`; --probe on this body: no hit.
-// OPEN (pass 3, opus): the bytes home BOTH parameters after `push ecx` (psc EBX, object ESI) and the tag lands in
-// object's ESI: object and tag are one candidate (alloc --solve on this body: "not allocation order").  Reusing the
-// parameter, `object = (void *) p->classifyRecordingConnection( (SimObject *) object ); if( object == 0 ) return 0;
-// .. stream->write( (UInt8) (Int32) object );`, gives the original's code with EBX/ESI swapped (27 of 30, 66 bytes:
-// p and object tie at 4 and object wins); `Int32 tag = (Int32) object; tag = classify( (SimObject *) tag )` 13 of 30
-// (moves before push ecx).  A contortion either way: kept as is.  Note ESI has no byte register, which is why the
-// original's write( (UInt8) tag ) goes through EDX: the write form is right.
-// OPEN (pass 4, opus): 26 of 30; --scratch: every request with a known original register agrees with the round: the
-// difference is the candidates' homes (both parameters to EBX/ESI before the call), not a scratch register.  Not retried.
 //@WRITTEN 0x0041b720 ssRecordPacketEvent
 StreamIO *ssRecordPacketEvent( void *psc, void *object )
 {
    PlayerPacketStreamClient *p = (PlayerPacketStreamClient *) psc;
-   SimObject *o = (SimObject *) object;
-   const Int32 tag = p->classifyRecordingConnection( o );                    // 0x0041b72b
+   const DWORD tag = p->classifyRecordingConnection( (SimObject *) object );   // 0x0041b72b
    if( tag == 0 )
       return 0;                                                              // 0x0041b736
    StreamIO *stream = p->getOwner()->getRecorderStream( p );                 // 0x0041b742
    stream->write( (UInt8) tag );                                             // 0x0041b74d..0x0041b759
    return stream;
 }
 
 //---------------------------------------------------------------------------------------------
 // PlayerPacketStreamClient::updateDemoRecording -- 0x0041b764, 460 B, one caller (the delegate's addStreamClients,
 // 0x0045e1c8).  Starts the recording's own header when this is a client PSC on a Record-mode stream
 // that has not started yet ([psc+0x85]):
 //     stream = owner->getRecorderStream( this, -1 )
 //     stream->getStatus() != OK -> printf( "ERROR: recording file error, not recording" ) ;
 //                                  [psc+0x85] = 0 ; return
 //     write( 1, tag 1 ) ; write( 1, len ) ; write( len, "V 001.000r" )     -- ssRecordArms.cpp's tag 1
 //     [psc+0x80] = stream->getPosition() ; write( 4, 0.0f ) ; write( 4, 0.0f )   -- start and end offsets
 //     SimGame::isRecording = true                                          (ds:0x00704691)
 //     t = $pref::RecordTimeOut ; t != 0.0f (ds:0x0041b930) -> [psc+0x90]++ ; post a RecordingTimeoutEvent
 //         (0x46d, id = [psc+0x90]) at now + 60.0f (ds:0x0041b934) * t to this PSC (0x27c)
 //---------------------------------------------------------------------------------------------
 //@WRITTEN 0x0041b764 PlayerPacketStreamClient::updateDemoRecording
```

## 72. `SimGui::HudMtrWeapDisplay::onAdd` 0x00521f54 (src/engine/SimGui/code/ssHudMtrWeapDisplay.cpp, 317 bytes, was DIFF)

2026-12-02 09:25, merge 5a81c2c96.
- HudMtrWeapDisplay::onAdd: a DWORD description tag keeps slot past the call: MATCH

```diff
@@ -41,54 +41,45 @@ enum {
 //@WRITTEN 0x00521dcc SimGui::HudMtrWeapDisplay::HudMtrWeapDisplay
 HudMtrWeapDisplay::HudMtrWeapDisplay()
 {
    m_options.push_back( OptionBackground );
    m_resourceSets[0].fontTag = IDFNT_HUD_LOW_RES;
    m_resourceSets[0].firstBitmapTag = GroupOnBitmap;
    m_resourceSets[0].secondBitmapTag = GroupOffBitmap;
    m_display[0].columnGap = 4; m_display[0].rowGap = 2;
    m_display[0].baseline = -1; m_display[0].groupWidth = 10;
    m_display[0].nameWidth = 45; m_display[0].gaugeWidth = 30;
    m_display[0].rowHeight = 7; m_display[0].headerGap = 2;
    m_display[0].slack = Console->getIntVariable( "$Localize::HudWeapDispSlack_LR", 0 );
    m_resourceSets[1].fontTag = IDFNT_HUD_HIGH_RES;
    m_resourceSets[1].firstBitmapTag = GroupOnBitmap;
    m_resourceSets[1].secondBitmapTag = GroupOffBitmap;
    m_display[1].columnGap = 4; m_display[1].rowGap = 5;
    m_display[1].baseline = -3; m_display[1].groupWidth = 15;
    m_display[1].nameWidth = 60; m_display[1].gaugeWidth = 60;
    m_display[1].rowHeight = 8; m_display[1].headerGap = 4;
    m_display[1].slack = Console->getIntVariable( "$Localize::HudWeapDispSlack_LR", 0 );   // shipped 0x00521f1e reads the _LR name here too, not _HR
    m_extraCount = 0; m_firstExtra = 0; m_weaponHeight = 0;
 }
 
-// OPEN (pass 1, opus): 86/101 of 111 without the stand-in.  ssm alloc: found 8.01 just above slot 8, found gets no
-// register (a byte value with EBX taken), as shipped; slot gets EAX in ours, EBP in the original: --solve "slot must not
-// be a register candidate" 87/111 is the best a priority gives, so it is slot's live range: the original keeps slot alive
-// past ssDescribeSingleMountedType, a mention after the call with no code (ssPostLoadoutActionEvents has the same
-// pattern and the same open question).  Tried: climb (readlocal..asgncond): onceuse, no slot local, 88/103, not kept: the
-// original names slot (it sits in EBP and is copied to EAX for the call).  Left: the code-free mention after the call.
-// OPEN (pass 2, opus): not a handle class: slot lives in EBP in the original, and a class-typed local is always a memory
-// variable (homed, reloaded).
 //@WRITTEN 0x00521f54 SimGui::HudMtrWeapDisplay::onAdd
 bool HudMtrWeapDisplay::onAdd()
 {
    if( !Parent::onAdd() ) return false;
    m_display[0].grayFont = SimResource::loadByTag( manager, IDFNT_HUD_LOW_RES_GRAY, true );
    m_display[1].grayFont = SimResource::loadByTag( manager, IDFNT_HUD_HIGH_RES_GRAY, true );
    m_display[0].dimFont = SimResource::loadByTag( manager, IDFNT_HUD_LOW_RES_DIM, true );
    m_display[1].dimFont = SimResource::loadByTag( manager, IDFNT_HUD_HIGH_RES_DIM, true );
    Int32 count = m_watchedVehicle->vehicleDefinition->mountPointDefinitions.size();
    bool found = false;
    for( Int32 i = 0; i < count; ++i ) {
       MountPoint *slot = m_watchedVehicle->mountSlotAt( i );
-      if( !ssDescribeSingleMountedType( slot ) ) {
-         // OPEN (stand-in removed 2026-12-02): `(void) slot;` stood here and gave MATCH: a locator (one more counted use of slot), not source.  Its note: a mention AFTER the call keeps slot in ebp as shipped (before the call it does not: range, not weight). Same in ssPostLoadoutActionEvents.
-                           // Ruled out: slot declared/initialised before the loop, no slot local, Int32 type local, nested/else forms, found types, an if-return mountSlotAt.
+      DWORD descTag = ssDescribeSingleMountedType( slot );
+      if( !descTag ) {
          if( !found ) { m_firstExtra = i; found++; }
          ++m_extraCount;
       } else if( found ) break;
    }
    return true;
 }
 
 //@WRITTEN 0x00522094 SimGui::HudMtrWeapDisplay::setHudDisplayMode
```

## 73. `SimGui::OmniwebDelegate::showScanMovie` 0x00543f4c (src/game/code/ssOmniwebDelegate.cpp, 133 bytes, was DIFF)

2026-12-02 09:25, merge 5a81c2c96.
- showScanMovie: a DWORD movie tag gives scan its call-crossing register: MATCH

```diff
@@ -81,54 +81,45 @@ void OmniwebDelegate::setViewControls( bool scanView )
 // The tabs switch the view, a pick in either list refreshes the view's detail, and the back button leaves the screen.
 //@WRITTEN 0x00543eb4 SimGui::OmniwebDelegate::onMessage
 DWORD OmniwebDelegate::onMessage( SimObject *sender, DWORD msg )
 {
    switch( msg )
    {
       case MsgEncyclopediaTab:
          setViewControls( false );
          showEncyclopediaText();
          break;
       case MsgScanTab:
          setViewControls( true );
          showScanMovie();
          break;
       case MsgScanSelected:
          showScanMovie();
          break;
       case MsgEncyclopediaSelected:
          showEncyclopediaText();
          break;
       case MsgBack:
       {
          m_canvas->onMessage( this, gCampaignRoster.campaign->unidentifiedFlag30 ? MsgLeaveLoaded : MsgLeave );
          return 0;
       }
    }
    return Parent::onMessage( sender, msg );
 }
 
 // Plays the movie of the selected scan row, when its entry type has one.
-// OPEN (pass 1, opus): 48/49 of 51 without the stand-in: the original holds scan in EBX (`mov ebx,eax; mov eax,ebx`
-// before getActionRowResourceTag), ours passes it straight in EAX.  ssm alloc --solve: "no change of priorities
-// improves: the difference is not allocation order" -- it is scan's live range: the original keeps scan alive past
-// the call (one mention after it, the stand-in's place) with no code.  Tried: climb (readlocal..asgncond): asgncond
-// `if( ( movieTag = scan->getActionRowResourceTag() ) != 0 )` 49/50 but 135 bytes (worse frame), not kept.  No
-// code-free natural mention of scan after the call found (a test of scan, open( tag ) has no other overload).
-// OPEN (pass 2, opus): not a handle class: the original keeps scan in EBX, and a class-typed local is always a memory variable
-// (homed, reloaded); the original's frame has no home for it.
 //@WRITTEN 0x00543f4c SimGui::OmniwebDelegate::showScanMovie
 void OmniwebDelegate::showScanMovie()
 {
    Control *content = m_canvas->getContentControl();
    SimGui::SmackerCtrl *movie;
    GuiScanXList *scan;
    movie = dynamic_cast<SimGui::SmackerCtrl *>( content->findControlWithTag( TagScanMovie ) );
    scan = dynamic_cast<GuiScanXList *>( content->findControlWithTag( TagScanList ) );
-   Int32 movieTag = scan->getActionRowResourceTag();
-   // OPEN (stand-in removed 2026-12-02): `(void) scan;` stood here and gave MATCH: a locator (one more counted use of scan), not source.  Its note: the original mentions scan once more (ssm try --probe: the one probe that matches).  Tried: (a) `if( movieTag ) { if( scan ) ...` and (c) scan inlined into movieTag (both DIFF); (b) scan is a local, not a receiver
+   DWORD movieTag = scan->getActionRowResourceTag();
    if( movieTag )
       movie->open( movieTag );
 }
 
 // Formats the text of the selected encyclopedia entry to the text control's width and sizes the control to it.
 //@WRITTEN 0x00543fd4 SimGui::OmniwebDelegate::showEncyclopediaText
```

## 74. `SimGui::GuiButton::drawMultiBitmapPanel` 0x004da480 (src/engine/SimGui/code/ssGuiButton.cpp, 960 bytes, was DIFF)

2026-12-02 07:46, merge e38326e50.
- GuiButton::drawMultiBitmapPanel: MATCH, outline colour in the call, font per branch

```diff
@@ -422,192 +422,179 @@ void GuiButton::drawWrappedText(GFXSurface *sfc, Point2I offset)
 // GuiButton::drawMountSizeButton -- 0x004d9ebc (Ghidra "loadMountSizeResource"), onRender's arm
 // for mode 3 and anything above 8.  "mount_size.pba" on first use (all its frames transparent);
 // a left cap (12 inactive, 13 idle, 14 focused) and right cap (15 / 16 / 17) joined by two rules
 // (0xf2 inactive, 0xec focused, 0xef idle); with a size letter at [+0x37c], its frame (S 0, M 1,
 // L 2, X 3, either case) beside the left cap and a divider at x+0x13-4 (0xed unless inactive);
 // the label at [+0x2e8] (twice the cap width without a letter) and the second label at [+0x2ec]
 // plus three cap widths, each centred on the cap's height.  Halvings are plain shifts.
 //@WRITTEN 0x004d9ebc GuiButton::drawMountSizeButton
 void GuiButton::drawMountSizeButton(GFXSurface *sfc, Point2I offset)
 {
    if (!(bool)m_mountSizeBitmapArray)                                           // 0x004d9eed
    {
       m_mountSizeBitmapArray = SimResource::loadByName(manager, "mount_size.pba", true);   // 0x004d9f03..0x004d9f22
       for (int i = 0; i < m_mountSizeBitmapArray->getCount(); i++)              // 0x004d9f69..0x004d9f77
          m_mountSizeBitmapArray->getBitmap(i)->attribute |= BMA_TRANSPARENT;
    }
 
    GFXBitmap *right, *left;
    DWORD colour;
    bool focused;
    focused = this == root->getFirstResponder();                         // 0x004d9f79..0x004d9f8e
    if (active)                                                          // 0x004d9f9b
    {
       colour = focused ? 0xec : 0xef;
       left  = m_buttonBitmapArray->getBitmap(focused ? 0xe : 0xd);
       right = m_buttonBitmapArray->getBitmap(focused ? 0x11 : 0x10);
    }
    else
    {
       colour = 0xf2;
       left  = m_buttonBitmapArray->getBitmap(0xc);                                    // 0x004da053..0x004da086
       right = m_buttonBitmapArray->getBitmap(0xf);                                    // 0x004da088..0x004da0c0
    }
    sfc->drawBitmap2d(left, &offset, GFX_FLIP_NONE);                     // 0x004da0d2
    Point2I start( offset.x + left->width, offset.y );
    Point2I end( offset.x + extent.x - right->width - 1, offset.y );
    sfc->drawLine2d(&start, &end, colour);                               // 0x004da11f
    start.y += extent.y - 1;                                             // 0x004da129
    end.y   += extent.y - 1;                                             // 0x004da133
    sfc->drawLine2d(&start, &end, colour);                               // 0x004da14c
    end.y = offset.y;                                                    // 0x004da155
    sfc->drawBitmap2d(right, &end, GFX_FLIP_NONE);                       // 0x004da169
 
    if (m_mountSize[0])                                                  // 0x004da174
    {
       Int32 frame = 0;                                                  // 0x004da17c
       switch (m_mountSize[0])                                           // 0x004da17f..0x004da1a6
       {
          case 'M':
          case 'm':
             frame = 1;
             break;
          case 'L':
          case 'l':
             frame = 2;
             break;
          case 'X':
          case 'x':
             frame = 3;
             break;
       }
       GFXBitmap *size = m_mountSizeBitmapArray->getBitmap(frame);               // 0x004da1c1..0x004da200
       Point2I drawAt(offset.x + left->width + 2,                            // 0x004da20b
                  ((left->height - size->height) >> 1) + offset.y);      // 0x004da216
       sfc->drawBitmap2d(size, &drawAt, GFX_FLIP_NONE);                      // 0x004da23d
       m_primaryTextXOffset = 0x13;                                                   // 0x004da245
       start.set( offset.x + m_primaryTextXOffset - 4, offset.y + 1 );
       end.set( offset.x + m_primaryTextXOffset - 4, offset.y + extent.y - 2 );
       if (colour != 0xf2)                                               // 0x004da2a0
          colour = 0xed;                                                 // 0x004da2a7
       sfc->drawLine2d(&start, &end, colour);                            // 0x004da2ca
    }
 
    Resource<GFXFont> *fontResource;
    if (active)                                                          // 0x004da2d5
       fontResource = stateDepressed ? &hFontHL : &hFont;
    else
       fontResource = &hFontDisabled;
    GFXFont *font = *fontResource;
    if (font)                                                            // 0x004da308
    {
       if (!m_mountSize[0])                                              // 0x004da316
          m_primaryTextXOffset = 2 * left->width;                           // 0x004da31d
       Point2I drawAt(offset.x + m_primaryTextXOffset,                                    // 0x004da32e
                  ((left->height - font->getHeight()) >> 1) + offset.y + textVPosDelta);   // 0x004da352
       sfc->drawText_p(font, &drawAt, text);                                 // 0x004da39b
    }
 
    Resource<GFXFont> *font2Resource;
    if (active)                                                          // 0x004da3a6
       font2Resource = stateDepressed ? &m_text2FontHL : &m_text2Font;
    else
       font2Resource = &m_text2FontDisabled;
    font = *font2Resource;
    if (font && m_text2[0])                                             // 0x004da3d9 / 0x004da3e7
    {
       Point2I drawAt(offset.x + m_secondaryTextXOffset + 2 * left->width + left->width,   // 0x004da404
                  ((left->height - font->getHeight()) >> 1) + offset.y + m_secondaryTextVPosDelta);   // 0x004da42e
       sfc->drawText_p(font, &drawAt, m_text2);                             // 0x004da471
    }
 }
 
 // GuiButton::drawMultiBitmapPanel -- 0x004da480, onRender's arm for modes 0..2.  The cap frame
 // by mode and state (mode 0: 4 inactive, 5 idle, 6 focused, 7 focused and pressed; mode 2: 0..3;
 // others 8..11), a rect between the caps outlined (0xf3 inactive, 0xec focused, 0xef idle) and
 // filled 0xf4 one in, the cap at both ends (mirrored on the right), then the label centred in the
 // font for the state.  Both halvings are plain shifts.
-// OPEN: drawMultiBitmapPanel, 168 of 327 (313 by layout): only the first arm's (mode 2) !active getBitmap(0) differs: the original keeps the array pointer in esi and the result in ecx (then esi), as in the active parts; ours, as in the other two arms, slots the pointer and loads straight into esi.  Tried for that arm: `if( active )` first (exact 234, layout 287), one ?: over both calls, getBitmap(0) / a block-local frame / a dummy ?: index, (*array).getBitmap, `root->getFirstResponder() == this`, a GFXBitmapArray& local in the active part.
-// OPEN (pass 2, opus): unchanged, 168/327 (313 layout; frame 0x44 against 0x40: our spilled array pointer).  Tried: `(*m_buttonBitmapArray)[
-// SmallDisabledCap]` in the first and second arms (no change at all); Tribes' fearGuiSlider form `GFXBitmapArray *bma = m_buttonBitmapArray;`
-// at function level used in all arms (267-308 layout), in only the first arm (253 exact, 308 layout), block-local to the first arm's
-// !active call (175/311); --probe (no hit).
-// OPEN (pass 3, opus): --flow's 2-against-3 phi over the +0x14 loads was the first arm's array pointer (tool reading the slot).
-// The font as Tribes' FearGuiTabMenu writes it, `GFXFont *font = !active ? hFontDisabled : (stateDepressed ? hFontHL : hFont);`
-// (the sweep's chain), puts the first arm right: 311/327 (318 layout), 945 against 960 bytes.  Left: the original converts the
-// Resource in each arm (`lea eax,[+0x1d4]`, test, load, `xor esi,esi`; then the selected address, the same), ours once after a
-// joined address; every form that gives that tail (`if( !active ) font = hFontDisabled; else font = stateDepressed ? hFontHL :
-// hFont;`, `else if( stateDepressed )`, casts per arm `(GFXFont *) hFontDisabled : (GFXFont *) ( .. )`) brings the first arm's
-// spill back (158-168 exact, 977 bytes).
... (82 more lines: git diff -W 521807b7f e38326e50 -- src/engine/SimGui/code/ssGuiButton.cpp)
```

## 75. `SimGui::GuiActiveArray` 0x004f8490 (src/game/code/ssActiveArray.cpp, 127 bytes, was DIFF)

2026-12-02 06:05, merge 5f18600e6.
- Merge: compile after a named predecessor; GuiActiveArray constructor matches

```diff
(no hunk names the function: the change was elsewhere, e.g. a header, a type, another function of the unit)
```

## 76. `PlayerManager::sendScoreboardColumns` 0x0041d538 (src/game/code/PlayerManager.cpp, 176 bytes, was DIFF)

2026-12-02 05:38, merge 831e03b9b.
- sendScoreboardColumns MATCH: start advances in the if's arm, else break

```diff
@@ -650,33 +650,33 @@ void PlayerManager::buildScoreboardColumns()
 // 0x0041d538: both loops post one event even when their column count is zero.  The shipped loop tests start + taken
 // against the count BEFORE advancing start, so the event's taken is read twice and start moves only when the loop goes round again.
 //@WRITTEN 0x0041d538 PlayerManager::sendScoreboardColumns
 void PlayerManager::sendScoreboardColumns( int destId )
 {
-   // OPEN (stand-in removed 2026-12-02): `(void) manager;` stood here and gave MATCH: a locator (one more counted use of manager), not source.  Its note: the shipped code mentions this/manager once more, anywhere in the body (weight, not range); no code.
-                                                    // Ruled out: AssertFatal (compiles to nothing), getManager(), per-loop start locals, shared ev, while/for forms, operand order.
    Int32 start = 0;
    for( ;; )
    {
       ScoreColumnInfoEvent *ev = new ScoreColumnInfoEvent( destId, this, true, start );
       manager->postCurrentEvent( ev );
-      if( ev->taken + start >= playerColumnCount )
+      if( ev->taken + start < playerColumnCount )
+         start += ev->taken;
+      else
          break;
-      start += ev->taken;
    }
    start = 0;
    for( ;; )
    {
       ScoreColumnInfoEvent *ev = new ScoreColumnInfoEvent( destId, this, false, start );
       manager->postCurrentEvent( ev );
-      if( ev->taken + start >= teamColumnCount )
+      if( ev->taken + start < teamColumnCount )
+         start += ev->taken;
+      else
          break;
-      start += ev->taken;
    }
    PlayerRep *target = findEntryById( destId );
    if( target )
       target->scoreCellSeq = -1;
 }
 
 // 0x0041d5e8, 72 B.  The client's half of a scoreboard row (arm 0x460): a player row replaces the named rep's score cells, a team row
 // (only when teams are on, ds:0x006cace8) one of the four team rows.  An unknown player id is dropped.
 //@WRITTEN 0x0041d5e8 PlayerManager::copyScoreboardNamesForEvent
```

## 77. `ssPackOptionalQuantizedFields` 0x0046788c (src/game/code/ssVehicleParts.cpp, 320 bytes, was DIFF)

2026-12-02 05:38, merge 831e03b9b.
- ssPackOptionalQuantizedFields MATCH: width test joined to the enabled test

```diff
@@ -1117,40 +1117,36 @@ void ssHandleSubsystemToggleEvent( SSShieldRecord *rec, const SimActionEvent *ev
 // 0x0046788c, 300 B.  The +0xa04 record (the shield record, ssShieldRecordInit).  Reader:
 // ssUnpackOptionalQuantizedFields (0x004679cc).  Widths (wA, wB, wC) = (4, 5, 7) or (0, 0, 7).
 //   wA value: fwd__ftol 0x00466d50 = ftol( (1.0f - [rec+0x24]) * ((1<<wA) - 1) + 0.05f )
 //             (ds:0x00466d80 = 1.0f, ds:0x00466d84 = 0.05f)
 //   wB value: ftol( [rec+0x1c] (0x00466af4) * 1/(2pi) (TBYTE ds:0x004679bc) * (1<<wB) + 0.01f )
 //   wC value: ftol( [rec+0x20] / [[rec]+0xb4] * ((1<<wC) - 1) )
 // ROUND 39 CE: THE STACK PARAMETERS ARE (wC, wB), in that order -- the callers push 7 first
 // (0x00481044 `push 7 ; push 5`) and the body reads wB at [ebp+8], wC at [ebp+0xc].  The mangled name
 // is the same three longs either way.  inc/ssVehiclePack.h still names the last two (wB, wC): names only.
 //@WRITTEN 0x0046788c ssPackOptionalQuantizedFields
 void ssPackOptionalQuantizedFields( SSShieldRecord *rec, BitStream *bs, Int32 wA, Int32 wC, Int32 wB )
 {
-   // OPEN (stand-in removed 2026-12-02): `(void) wA;` stood here and gave MATCH: a locator (one more counted use of wA), not source.  Its note: --probe: the original mentions wA once more than we do (it stays in edi; without this wC takes edi and wA spills).
-                  // Ruled out: && in place of the nested ifs, `wA || wB`, a value local, an SSShieldRecord member form (80, as without).
-   if( bs->writeFlag( rec->enabled != 0 && rec->shield != 0 ) )      // 0x004678af
+   // The width test is part of the enabled test, as the reader ssUnpackOptionalQuantizedFieldsToShield writes it.
+   if( bs->writeFlag( rec->enabled != 0 && rec->shield != 0 ) && ( wA != 0 || wB != 0 ) )   // 0x004678af, 0x004678bc..0x004678c5
    {
-      if( wA != 0 || wB != 0 )                                              // 0x004678bc..0x004678c5
-      {
-         // ROUND 39 CE: the three flags are bool members passed as they are (`mov dl,[ebx+0x31]`),
-         // and the two values come from the record's own two routines, 0x00466d50 and 0x00466af4.
-         bs->writeFlag( (bool &) rec->trackingActive );                               // 0x004678d0
-         if( wA != 0 )                                                      // 0x004678d7
-            if( bs->writeFlag( (bool &) rec->blendValid ) )                       // 0x004678de
-               bs->writeInt( ssShieldRecQuantize( rec, 1 << wA ), wA );     // 0x004678f2 / 0x004678fd
-         if( wB != 0 )                                                      // 0x00467907
-            if( bs->writeFlag( (bool &) rec->dirty ) )                       // 0x0046790e
-               bs->writeInt( (Int32) ( rec->getReducedAngle() * ( 1.0L / ( 2.0L * M_PI ) ) *
-                                 (long double) ( 1 << wB ) + 0.01f ), wB );   // 0x00467919 / 0x0046794a
-      }
+      // ROUND 39 CE: the three flags are bool members passed as they are (`mov dl,[ebx+0x31]`),
+      // and the two values come from the record's own two routines, 0x00466d50 and 0x00466af4.
+      bs->writeFlag( (bool &) rec->trackingActive );                               // 0x004678d0
+      if( wA != 0 )                                                      // 0x004678d7
+         if( bs->writeFlag( (bool &) rec->blendValid ) )                       // 0x004678de
+            bs->writeInt( ssShieldRecQuantize( rec, 1 << wA ), wA );     // 0x004678f2 / 0x004678fd
+      if( wB != 0 )                                                      // 0x00467907
+         if( bs->writeFlag( (bool &) rec->dirty ) )                       // 0x0046790e
+            bs->writeInt( (Int32) ( rec->getReducedAngle() * ( 1.0L / ( 2.0L * M_PI ) ) *
+                              (long double) ( 1 << wB ) + 0.01f ), wB );   // 0x00467919 / 0x0046794a
    }
    if( wC != 0 )                                                            // 0x00467952
       if( bs->writeFlag( rec->clampDirty != 0 && rec->shield != 0 ) )   // 0x0046796e
          bs->writeInt( (Int32) ( (long double) rec->strength / ( (SSPackCompDef *) rec->shield )->floatB4 *
                            (long double) ( ( 1 << wC ) - 1 ) ), wC );   // 0x004679a1
    rec->clampDirty = 0;                                                     // 0x004679a6
    rec->blendValid = 0;
    rec->dirty = 0;
 }
 
 //@WRITTEN 0x004679cc ssUnpackOptionalQuantizedFieldsToShield
```

## 78. `SimGui::GuiFancyList::drawHeaderCell` 0x004fba78 (src/engine/SimGui/code/simGuiFancyList.cpp, 774 bytes, was DIFF)

2026-12-02 03:24, merge e19c57641.
- drawHeaderCell: strlen into a named length local gives lea edi,[eax-1]

```diff
@@ -968,77 +968,69 @@ void GuiFancyList::drawColumn(GFXSurface *sfc, bool hasSel, Point2I offset, Rect
 // GuiFancyList::drawEntry -- 0x004fba1c (slot 74; GuiIRCServerFancyList overrides it, 0x004c54ac):
 // the base cell is only its bottom rule, in the line colour.
 //@WRITTEN 0x004fba1c GuiFancyList::drawEntry
 void GuiFancyList::drawEntry(GFXSurface *sfc, Int32 column, Point2I offset, Int32)
 {
    Point2I a(offset.x, offset.y + m_rowHeight);       // 0x004fba35 0x004fba3a
    Point2I b(m_columns[column].width + offset.x, a.y); // 0x004fba56 0x004fba59
    sfc->drawLine2d(&a, &b, m_lineColor);              // 0x004fba6d [+0x354]
 }
 
 // GuiFancyList::drawHeaderCell -- 0x004fba78 (slot 73).  Fill the cell (0x34c), outline it (0x350;
 // every column but the first one pixel wider to the left), then a named column's title in hFont:
 // whole when it fits with the sort arrow, else cut back character by character to fit before a
 // "...", and for the sort column the arrow bitmap (0x31c), flipped vertically when m_sortInc.
-// OPEN: drawHeaderCell, 270 of 271 (i declared before the loop placed `lea eax,[buf]`): only `lea edi,[eax-1]` after strlen (ours: mov edi,eax; dec edi) differs. Tried: --probe (twice), i as long/Int32/int/UInt32, a len local, pre-decrement form, strcpy's result chained into strlen, `+ -1`, `-1 +`, `- 1U`, `(Int32) strlen`, `i = strlen; i--;`, i at function scope, buf at function scope, `i > -1`.
-// OPEN (pass 2, opus): class 3, unchanged.  Also tried: `Int32 i = strlen(buf) - 1; for (; i >= 0; i--)` (no change),
-// `while (--i >= 0)` (264), `for (Int32 i = strlen(buf); i-- > 0; )` (260), `buf[i] = '\0'` (no change); --shapes --climb: nothing.
-// OPEN (pass 3, opus): unchanged, 270/271.  Bytes-first reading gives this body (the [ebp-0x20] pointer that walks with i is
-// the compiler's strength reduction of buf[i]); only the `- 1` differs (`lea edi,[eax-1]` after the pop: the strlen result
-// is not assigned to i first).  Not retried: every spelling of the initialiser above was.
-// OPEN (pass 4, opus): 270/271; not a scratch-register difference (`lea edi,[eax-1]` against `mov edi,eax; dec edi` is
-// code selection for i's initialiser), so --scratch does not apply.  Not retried.
 //@WRITTEN 0x004fba78 GuiFancyList::drawHeaderCell
 void GuiFancyList::drawHeaderCell(GFXSurface *sfc, Int32 column, Point2I offset)
 {
    RectI r(offset.x, offset.y, m_columns[column].width + offset.x - 1, offset.y + m_headerHeight - 1);   // 0x004fba8c..0x004fbac5
    sfc->drawRect2d_f(&r, m_fillColor);                // 0x004fbadb [+0x34c]
    if (column != 0)                                   // 0x004fbae3
       r.upperL.x--;                                   // 0x004fbae5
    sfc->drawRect2d(&r, m_borderColor);                // 0x004fbaf9 [+0x350]
    GFXFont *font = hFont;                             // 0x004fbafc..0x004fbb11
    if (m_columns[column].name[0])                     // 0x004fbb28
    {
       bool sorted = m_columns[column].index == m_sortColumn;    // 0x004fbb40
       Int32 textW = font->getStrWidth(m_columns[column].name) + 5;   // 0x004fbb60 0x004fbb63
       Int32 need = sorted ? m_sortBitmap->width + textW + 5 : textW;  // 0x004fbb6e
       Point2I pt;
       pt.x = offset.x + 3;
       pt.y = ((m_headerHeight - font->getHeight()) >> 1) + offset.y + textVPosDelta;   // 0x004fbb8f..0x004fbbb3
       if (need < r.lowerR.x - r.upperL.x)             // 0x004fbbc0
       {
          sfc->drawText_p(font, &pt, m_columns[column].name);   // 0x004fbbe8
          pt.x += textW;                               // 0x004fbbee
       }
       else
       {
          Int32 avail = r.lowerR.x - r.upperL.x - font->getStrWidth("...") - 5;   // 0x004fbbff..0x004fbc0f
          if (sorted)                                  // 0x004fbc17
             avail -= m_sortBitmap->width + 5;         // 0x004fbc28
          char buf[256];
          strcpy(buf, m_columns[column].name);         // 0x004fbc4d..0x004fbc6e
-         Int32 i;
-         for (i = strlen(buf) - 1; i >= 0; i--) // 0x004fbc72 0x004fbc87 0x004fbca9
+         Int32 length = strlen(buf);                  // 0x004fbc72
+         for (Int32 i = length - 1; i >= 0; i--)      // 0x004fbc78 0x004fbc87 0x004fbca9
          {
             buf[i] = 0;                               // 0x004fbc8e
             if (font->getStrWidth(buf) < avail)       // 0x004fbca1
                break;
          }
          sfc->drawText_p(font, &pt, buf);             // 0x004fbcbf
          pt.x += font->getStrWidth(buf) + 1;          // 0x004fbcd0
          sfc->drawText_p(font, &pt, "...");           // 0x004fbce5 0x006edba6
          pt.x += font->getStrWidth("...") + 5;        // 0x004fbcf7 0x006edbaa
       }
       if (sorted)                                     // 0x004fbcff
       {
          pt.y = ((m_headerHeight - m_sortBitmap->height) >> 1) + offset.y;   // 0x004fbd1c
          if (m_sortInc)                               // 0x004fbd27 [+0x328]
             sfc->drawBitmap2d(m_sortBitmap, &pt, GFX_FLIP_Y);   // 0x004fbd4b flip 2
          else
             sfc->drawBitmap2d(m_sortBitmap, &pt);     // 0x004fbd72 flip 0
       }
    }
 }
 
 // GuiFancyList's persistence, 0x004fbd80..0x004fc044.  The stream carries ten reserved words (written as zero, skipped when read) before
 // SimpleText's; the inspector shows the row count, a "fit" flag that is always off and the fixed cells.
 //@ 0x004fbd80
```

## 79. `SimGui::drawRoundedFrame` 0x004c1024 (src/engine/SimGui/code/simGuiFrameDraw.cpp, 519 bytes, was DIFF)

2026-12-02 03:02, merge 5d091a654.
- drawRoundedFrame: name the lower-left corner's x, MATCH

```diff
@@ -58,75 +58,61 @@ void drawHudPanelBackground( GFXSurface *s, Int32 color, RectI rect )
 namespace SimGui
 {
 // 0x004c1024: a frame with clipped corners -- four edges inset two pixels from each corner, and
 // three pixels rounding every corner.  GuiBmpList::drawCell draws each cell's twice.
-// OPEN (pass 3, opus): 179/190 (187 layout; was 151/153): the sweep's chain (`a.set( .. )` / `b.set( .. )` for the third
-// line, `a = r->upperL;` and `a = r->lowerR;` for the corners) with `.set` for the second corner (`a = Point2I( .. )` there
-// gives 182 but a 0x20 frame).  Left: the frame is 0x14 against 0x18: the original copies color through a frame temporary
-// for the LAST TWO drawPoint2d calls, ours for the last only.  --flow: the same blocks, only frame-offset counts differ.
-// Tried on the last corner: `a.set( r->lowerR.x - 1, r->lowerR.y - 1 )`, field-by-field, `a.x -= 1`, `--a.x` (worse or same).
-// OPEN (pass 1, opus): the 5th corner point's inline in_color temp gets EAX where the original
-// keeps it in a slot (36 table entries, 31-entry cut); solve: "b must outrank <temp>: 2.00 short" =
-// b (Point2I, &b: quartered less 3) needs 20 counted uses, has 12 (b.set( b.x, .. ) gives 15);
-// tried: every a.set as a = Point2I( .. ) (182 exact, +25 bytes: not the original), field stores
-// for each set/ctor (worse), Point2I a, b; + set (same output), a = r->upperL / lowerR as a.set
-// (worse); --shapes --climb: only structcopy
-// OPEN (pass 4, coordinator, 2026-12-02): sweep i: `Int32 y = r->lowerR.y; a.y = y;` (or `Int32 right = r->lowerR.x; a.x =
-// right;`) with b still re-reading the member gives MATCH: one more candidate above the 31-entry cut, used ONCE.  A locator, not
-// kept: the natural two-use form (`a.y = bottom; b.y = bottom;`) gives 188, `a.y = b.y = ..` 177, `b.y = a.y` 178, a `top` or
-// `left` local 180/184.  So the original has one single-use named value somewhere in this function; not found which.
 //@WRITTEN 0x004c1024 drawRoundedFrame
 void drawRoundedFrame(GFXSurface *sfc, const RectI *r, DWORD color)
 {
    Point2I a(r->upperL.x + 2, r->upperL.y);                             // 0x004c102f..0x004c103a
    Point2I b(r->lowerR.x - 2, r->upperL.y);                             // 0x004c103e..0x004c104f
    sfc->drawLine2d(&a, &b, color);                                      // 0x004c1061
    a.y = r->lowerR.y;                                                   // 0x004c1067
    b.y = r->lowerR.y;                                                   // 0x004c1070
    sfc->drawLine2d(&a, &b, color);                                      // 0x004c1082
    a.set( r->upperL.x, r->upperL.y + 2 );
    b.set( r->upperL.x, r->lowerR.y - 2 );
    sfc->drawLine2d(&a, &b, color);                                      // 0x004c10b4
    a.x = r->lowerR.x;                                                   // 0x004c10ba
    b.x = r->lowerR.x;                                                   // 0x004c10c2
    sfc->drawLine2d(&a, &b, color);                                      // 0x004c10d4
 
    a = r->upperL;
    a.x++;                                                               // 0x004c10e5
    a.y++;                                                               // 0x004c10e8
    sfc->drawPoint2d(&a, color);                                         // 0x004c10f9
    a.x++;                                                               // 0x004c1102
    sfc->drawPoint2d(&a, color);                                         // 0x004c110e
    a.x--;                                                               // 0x004c1111
    a.y++;                                                               // 0x004c111a
    sfc->drawPoint2d(&a, color);                                         // 0x004c1127
 
-   a.set( r->upperL.x + 1, r->lowerR.y - 1 );
+   Int32 left = r->upperL.x + 1;
+   a.set( left, r->lowerR.y - 1 );
    sfc->drawPoint2d(&a, color);                                         // 0x004c1147
    a.x++;                                                               // 0x004c1150
    sfc->drawPoint2d(&a, color);                                         // 0x004c115c
    a.x--;                                                               // 0x004c115f
    a.y--;                                                               // 0x004c1168
    sfc->drawPoint2d(&a, color);                                         // 0x004c1175
 
    a.set( r->lowerR.x - 1, r->upperL.y + 1 );
    sfc->drawPoint2d(&a, color);                                         // 0x004c1196
    a.x--;                                                               // 0x004c119f
    sfc->drawPoint2d(&a, color);                                         // 0x004c11ab
    a.x++;                                                               // 0x004c11ae
    a.y++;                                                               // 0x004c11b7
    sfc->drawPoint2d(&a, color);                                         // 0x004c11c4
 
    a = r->lowerR;
    a.x--;                                                               // 0x004c11d6
    a.y--;                                                               // 0x004c11d9
    sfc->drawPoint2d(&a, color);                                         // 0x004c11ea
    a.x--;                                                               // 0x004c11ed
    sfc->drawPoint2d(&a, color);                                         // 0x004c1203
    a.x++;                                                               // 0x004c1206
    a.y--;                                                               // 0x004c1209
    sfc->drawPoint2d(&a, color);                                         // 0x004c1220
 }
 
 // 0x004c122c: a frame of dashes -- the top and bottom edges as dashed runs, the left and right
 // edges likewise (the horizontal ones start two pixels in, the vertical ones one pixel in).
 //@WRITTEN 0x004c122c drawDashedFrame
```

## 80. `SimGui::GuiComboPopUp::onRender` 0x004de514 (src/engine/SimGui/code/ssGuiComboBox.cpp, 1020 bytes, was DIFF)

2026-12-02 03:02, merge 5d091a654.
- GuiComboPopUp::onRender: q3 as r.lowerR, last corner through set(), MATCH

```diff
@@ -145,97 +145,84 @@ void GuiComboPopUp::setPos( Int32 x, Int32 y )
 // 0x004de49c, 120 B (slot 43).  The area redrawn around the scroll control: three pixels each way.
 //@WRITTEN 0x004de49c GuiComboPopUp::onPreRender
 void GuiComboPopUp::onPreRender()
 {
    if( m_scroll )                                                                // 0x004de4a0..0x004de4a8
    {
       Point2I pos = m_scroll->position;                                          // 0x004de4aa..0x004de4ba
       pos.x -= 3;                                                                // 0x004de4c0
       pos.y -= 3;                                                                // 0x004de4c4
       Point2I ext = m_scroll->extent;                                            // 0x004de4be..0x004de4d8
       ext.x += 6;                                                                // 0x004de4dc
       ext.y += 6;                                                                // 0x004de4e1
       setUpdateRegion( pos, ext );                                               // 0x004de4e6..0x004de50a
    }
 }
 
 // 0x004de514, 1020 B (slot 30).  The frame of the drop-down: the update clip is the scroll control's rectangle grown by 3 / 2, a fill inside it, a
 // three-sided outline (open towards the combo box) and the four corner bitmaps; the scroll control (the child) is drawn last.
-// OPEN: GuiComboPopUp::onRender, 225 of 297: matches to the end except the last corner: the else-branch drawBitmap2d(m_bitmap, &p1, GFX_FLIP_XY) spills the converted bitmap pointer to [ebp-0x84] in ours and not in the original, so the frame is 4 bytes larger and every slot after shifts. Tried: --probe, p1.x/p1.y order (kept: y first scores better), a local for r.top(). Second pass: --each set() -> .x/.y stores and -> Point2I() assignment at every point (the .x/.y form of p3/q3 gives exact +41 but 1008 bytes against 1020), p1.set( x, y ) for the last corner (1047 bytes), x before y (layout -3): none kept.
-// OPEN (pass 3, opus): unchanged (274/297).  Also tried: `= Point2I( .. )` for each of p2, q2, p3, q3 in the m_below branch (every combination: 262..274, bytes 1049..1130), the last corner x first then y (and `r.upperL.y`: 271), `&r.upperL` for the FLIP_Y corner (no change).
-// OPEN (pass 4, opus): unchanged (225/297, 274).  From the bytes, the last corner: x is computed (eax), r.top() loaded into
-// EDX, x stored to p1.x, the bitmap conversion begun (`lea eax,[ebx+0x1d0]`), then y stored; the conversion's result stays
-// in EDX for the call where ours spills it to [ebp-0x84] (the frame's extra 4 bytes).  Tried (with `&r.upperL` for the
-// FLIP_Y corner or not): `p1 = Point2I( x, r.top() )` (1070 bytes), `p1.x = ..; p1.y = r.top();` (271 layout),
-// `p1.set( x, r.top() )` (1047), `p1 = r.upperL; p1.x = ..` (1029), `r.upperL.y` / `r.lowerR.x` spelt out (as now).
-// OPEN (pass 5, opus): 225/297 (274).  `alloc --scratch` #126 (line 228, the FLIP_X corner's `m_bitmap` load EDX against
-// the original's EAX, "a candidate") lies after the frame has already parted (one more cut `<temp>` than the original,
-// frames.md), so it is a consequence.  Tried: `&r.upperL` for the FLIP_Y corner with x then y (271), `r.right() + 1 -
-// m_bitmap->width` at line 228 (265), with every tail form of pass 4 (262..265); readlocal/chainsplit/predlocal/asgncond/
-// callargs --climb: nothing.
 //@WRITTEN 0x004de514 GuiComboPopUp::onRender
 void GuiComboPopUp::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
 {
    if( m_scroll )                                                                // 0x004de527
    {
       sfc->setFillMode( GFX_FILL_CONSTANT );                                     // 0x004de535
       sfc->setHazeSource( GFX_HAZE_NONE );                                       // 0x004de53f
       sfc->setShadeSource( GFX_SHADE_NONE );                                     // 0x004de54c
       sfc->setAlphaSource( GFX_ALPHA_NONE );                                     // 0x004de559
       RectI r( m_scroll->position.x - 3, m_scroll->position.y - 3,
                m_scroll->position.x + m_scroll->extent.x + 3, m_scroll->position.y + m_scroll->extent.y + 2 );   // 0x004de563..0x004de5c7
       sfc->setClipRect( &r );                                                    // 0x004de5cd..0x004de5f0
       Point2I p1, q1, p2, q2, p3, q3;
       r.left()++;                                                                // 0x004de5f3
       r.top()++;                                                                 // 0x004de5f9
       r.right() -= 2;                                                            // 0x004de5ff
       r.bottom() -= 2;                                                           // 0x004de606
       if( m_below == 1 )                                                         // 0x004de60d
          r.top()--;                                                              // 0x004de616
       else
          r.bottom()++;                                                           // 0x004de61e
       sfc->drawRect2d_f( &r, m_fillColor );                                      // 0x004de624..0x004de63c
       r.left()--;                                                                // 0x004de63f
       r.right()++;                                                               // 0x004de645
       if( m_below == 1 )                                                         // 0x004de64b
       {
          r.bottom()++;                                                           // 0x004de658
          p1 = r.upperL;                                                          // 0x004de65e
          q1.set( r.left(), r.bottom() - 2 );                               // 0x004de670
          p2.set( r.left() + 2, r.bottom() );                               // 0x004de691
          q2.set( r.right() - 2, r.bottom() );                              // 0x004de6b2
          p3.set( r.right(), r.bottom() - 2 );                              // 0x004de6d3
          q3.set( r.right(), r.top() );                                     // 0x004de6f4
       }
       else
       {
          r.top()--;                                                              // 0x004de714
          p1.set( r.left(), r.bottom() );                                         // 0x004de71a
          q1.set( r.left(), r.top() + 2 );                                        // 0x004de72e
          p2.set( r.left() + 2, r.top() );                                        // 0x004de747
          q2.set( r.right() - 2, r.top() );                                       // 0x004de752
          p3.set( r.right(), r.top() + 2 );                                       // 0x004de761
-         q3.set( r.right(), r.bottom() );                                        // 0x004de776
+         q3 = r.lowerR;
       }
       sfc->drawLine2d( &p1, &q1, m_borderColor );                                // 0x004de788
       sfc->drawLine2d( &p2, &q2, m_borderColor );                                // 0x004de79d
       sfc->drawLine2d( &p3, &q3, m_borderColor );                                // 0x004de7b2
       if( m_below == 1 )                                                         // 0x004de7c7
       {
          p1.set( r.left(), r.bottom() - m_bitmap->height + 1 );            // 0x004de7d4..0x004de7fe
          sfc->drawBitmap2d( m_bitmap, &p1, GFX_FLIP_NONE );                      // 0x004de801..0x004de82f
          p1.x = r.right() - m_bitmap->width + 1;                                 // 0x004de832..0x004de84d
          sfc->drawBitmap2d( m_bitmap, &p1, GFX_FLIP_X );                         // 0x004de850..0x004de878
       }
       else
       {
-         sfc->drawBitmap2d( m_bitmap, (Point2I *) &r, GFX_FLIP_Y );              // 0x004de87d..0x004de8a1
-         p1.y = r.top();
-         p1.x = r.right() - m_bitmap->width + 1;
+         sfc->drawBitmap2d( m_bitmap, &r.upperL, GFX_FLIP_Y );              // 0x004de87d..0x004de8a1
+         p1.set( r.right() - m_bitmap->width + 1, r.top() );
          sfc->drawBitmap2d( m_bitmap, &p1, GFX_FLIP_XY );                        // 0x004de8c2..0x004de8e8
       }
    }
    renderChildControls( sfc, offset, updateRect );                               // 0x004de8eb..0x004de902
 }
 
 // 0x004de910, 18 B.  (Responder onMouseDown, thunk 0x004df848.)
 //@WRITTEN 0x004de910 GuiComboPopUp::onMouseDown
```

## 81. `SimGui::GuiButton::drawWrappedText` 0x004d9940 (src/engine/SimGui/code/ssGuiButton.cpp, 1401 bytes, was DIFF)

2026-12-02 02:32, merge 1a121f98f.
- drawWrappedText matches: the line's width in a named local

```diff
@@ -312,132 +312,118 @@ void GuiButton::onRender(GFXSurface *sfc, Point2I offset, const Box2I &)
 //@WRITTEN 0x004d9748 GuiButton::drawBitmapFrame
 void GuiButton::drawBitmapFrame(GFXSurface *sfc, Point2I offset)
 {
    if (!(bool)m_frameBitmapArray)
       return;
 
    GFXBitmap *bitmap;
    if (active)
    {
       if (stateDepressed)
          bitmap = m_frameBitmapArray->getBitmap(GUI_BUTTON_FRAME_PRESSED);
       else
       {
          GFXBitmapArray &frames = *m_frameBitmapArray;
          bitmap = frames.getBitmap(this == root->getFirstResponder()
             ? GUI_BUTTON_FRAME_FOCUSED : GUI_BUTTON_FRAME_RESTING);
       }
    }
    else
    {
       if (m_frameBitmapArray->getCount() == GUI_BUTTON_DISABLED_FRAME_COUNT)
          bitmap = m_frameBitmapArray->getBitmap(GUI_BUTTON_FRAME_DISABLED);
       else
          bitmap = m_frameBitmapArray->getBitmap(GUI_BUTTON_FRAME_RESTING);
    }
 
    sfc->drawBitmap2d(bitmap, &offset, GFX_FLIP_NONE);
 
    if ((bool)m_frameBitmap)
    {
       Point2I size(extent.x - m_frameUpperLeftInset.x - m_frameLowerRightInset.x,
                    extent.y - m_frameUpperLeftInset.y - m_frameLowerRightInset.y);
       Point2I drawAt(offset.x + m_frameUpperLeftInset.x,
                  offset.y + m_frameUpperLeftInset.y);
       sfc->drawBitmap2d(m_frameBitmap, &drawAt, &size, GFX_FLIP_NONE);
    }
 }
 
 // GuiButton::drawWrappedText -- 0x004d9940. Mode 7 draws a tagged label over its optional
 // control bitmap, then frames the control with a focused or normal corner bitmap.
-// OPEN: drawWrappedText, 351 of 417 (410 by layout), everything above [ebp-0x64] exact: the right rule's end point.  The
-// original forms its address first (lea ecx), gives its y argument a slot ([ebp-0x68]) and stores x straight into the point
-// ([ebp-0x70]); ours stores both straight in, one slot fewer, so every later slot is 4 off.  The matched twin
-// GuiProfilePack::onRenderCell has the same statement and the same original code, and ours compiles it the original's way
-// there.  The same shape is open in drawMountSizeButton (its `end`).  Tried: the end as a named local or a temporary, x as
-// rightTop.x, every order of the terms, rightTop.y + extent.y - 8, borderColor as DWORD / UInt32 / Int32, --probe.  Round 77: an
-// `Int32 bottom = offset.y + extent.y - 4;` local gives the frame and 409 exact / 413 layout but computes y before x (the original
-// x first, y to its slot after): not kept.  Both points as temporaries, a rightBottom local, leftBottom.y, Int32( .. ): no gain.
-// OPEN (pass 2, opus): read at 0x004d9d2d: the end point is the `&Point2I( x, y )` temporary with y's by-value parameter cut to
-// a slot ([ebp-0x68]) and x kept in EAX: a register-cap boundary, as StaticShape::read's was.  Tried: textAt merged into drawAt
-// (322 / 410).  Next: `ssm alloc --solve` for the candidate that is one too many.
-// OPEN (pass 3, opus): 351/417 (410).  `alloc --scratch` #154 (the borderColor push EAX against EDX) follows from the same
-// cut: the original also homes borderColor's by-value copy ([ebp-0x74]) before the push.  Tried: a named `Point2I
-// rightBottom( .. )` and `= Point2I( .. )` (folded: the same code), `&Point2I( rightTop.x, .. )` (346/403).  Not reached:
-// `alloc --against --solve --solve-budget 150`.
 //@WRITTEN 0x004d9940 GuiButton::drawWrappedText
 void GuiButton::drawWrappedText(GFXSurface *sfc, Point2I offset)
 {
    Int32 borderColor;
    Point2I drawAt;
    if (!(bool)m_frameBitmapArray)
       return;
 
    if ((bool)m_controlBitmap)
    {
       drawAt.set(offset.x + 2, offset.y + 1);
       if (m_controlBitmapSize.x && m_controlBitmapSize.y)
          sfc->drawBitmap2d(m_controlBitmap, &drawAt, &m_controlBitmapSize, GFX_FLIP_NONE);
       else
          sfc->drawBitmap2d(m_controlBitmap, &drawAt, GFX_FLIP_NONE);
    }
    else if (helpTag && (bool)m_wrappedTextFont)
    {
       char line[GUI_BUTTON_WRAPPED_TEXT_LINE_BUFFER_SIZE];
       Vector<Int32> lineStarts(5);
       Vector<Int32> lineLengths(5);
       Int32 lineHeight;
       Point2I textAt;
       const char *label = SimTagDictionary::getString(helpTag);
       wrapText(m_wrappedTextFont, label, extent.x - GUI_BUTTON_WRAPPED_TEXT_WIDTH_INSET,
                lineStarts, lineLengths);
 
       lineHeight = m_wrappedTextFont->getHeight();
       textAt.x = offset.x;
       textAt.y = offset.y + (extent.y - lineHeight * lineStarts.size()) / 2;
       textAt.y -= GUI_BUTTON_WRAPPED_TEXT_TOP_INSET;
       for (Int32 i = 0; i < lineStarts.size(); i++)
       {
          textAt.x = offset.x;
          strncpy(line, label + lineStarts[i], lineLengths[i]);
          line[lineLengths[i]] = '\0';
-         textAt.x += (extent.x - m_wrappedTextFont->getStrWidth(line)) >> 1;
+         Int32 width = m_wrappedTextFont->getStrWidth(line);
+         textAt.x += (extent.x - width) >> 1;
          sfc->drawText_p(m_wrappedTextFont, &textAt, line);
          textAt.y += lineHeight;
       }
    }
 
    GFXBitmap *corner;
    if (this == root->getFirstResponder())
    {
       borderColor = GUI_BUTTON_WRAPPED_BORDER_FOCUSED_COLOR;
       corner = m_frameBitmapArray->getBitmap(GUI_BUTTON_WRAPPED_CORNER_FOCUSED_FRAME);
    }
    else
    {
       borderColor = GUI_BUTTON_WRAPPED_BORDER_NORMAL_COLOR;
       corner = m_frameBitmapArray->getBitmap(GUI_BUTTON_WRAPPED_CORNER_NORMAL_FRAME);
    }
    RectI topBorder(offset.x + 1, offset.y,
                    offset.x + extent.x - 3, offset.y + extent.y - 2);
    sfc->drawRect2d(&topBorder, borderColor);
 
    Point2I leftTop(offset.x, offset.y + 3);
    Point2I leftBottom(offset.x, offset.y + extent.y - 4);
    sfc->drawLine2d(&leftTop, &leftBottom, borderColor);
    Point2I rightTop(offset.x + extent.x - 2, offset.y + 4);
    sfc->drawLine2d(&rightTop, &Point2I(offset.x + extent.x - 2, offset.y + extent.y - 4), borderColor);
... (15 more lines: git diff -W 2388a634c 1a121f98f -- src/engine/SimGui/code/ssGuiButton.cpp)
```

## 82. `Vehicle::setTrackedTarget` 0x004708a0 (src/game/code/ssVehicleModule.cpp, 1336 bytes, was DIFF)

2026-12-02 02:02, merge 2388a634c.
- Vehicle::setTrackedTarget MATCH with a named child local; OPEN lines 8-12

```diff
@@ -5669,145 +5685,136 @@ namespace SimGui { extern bool gHudReticleTargetChanged; extern bool gHudReticle
 
 void ssHcClearTaskOnTargetDeleted( void *task, SimObject *deletedObject );   // 0x0042b840, ssHercSlotsClose.cpp
 
-// OPEN: 351/355 layout (347 exact). Fixed: Sfx::Manager::Play( getManager(), .. ) in both arms and the display name through a
-// typed local (Vehicle *v / StaticShape *s), which moves the esi copy onto the target as shipped.  Left: the double isRemoved()
-// bool registers (al/dl in the original, dl/cl in ours).  Tried: --probe (no hit), Play( manager ), find( manager ); a grid of
-// `target != 0 &&`, isDeleted(), and the child lookup's cast spellings (static_cast, (void *) argument): no change or worse.
-// OPEN (pass 2, opus): unchanged, 347/355 (351).  Bytes-first: this body; Turret::setTarget's twin text has the same head.
-// Tried in a grid (--combine, 17 variants): `target->getType().test( SSShapeGroupObjectType )` (8 bytes longer), `!= 0`
-// spellings, `artilleryAmmoWarned = false`, the `else if` as a nested `else { if .. }`, `trackedTarget == target`: no change.
-// OPEN (pass 3, opus): 347/355 (351).  --scratch: request #4 (isRemoved's first bool, `setne dl`: ours EDX, the original EAX):
-// "the original's round restarted here ... `mov esi,eax` before it": the original requests ESI for the child's result (a
-// declared or new candidate), ours assigns the parameter in place with no request.  Tried: `SimObject *obj` parameter with
-// `SimObject *target = obj;` (348), the child as one ternary assignment (347 layout), `bool removed = target &&
-// target->isRemoved(); if( removed )` (351, 1349 B), `isRemoved() == true` (350); shapes readlocal,chainsplit,asgncond: nothing.
 //@WRITTEN 0x004708a0 Vehicle::setTrackedTarget
 void Vehicle::setTrackedTarget( SimObject *target )
 {
    zigzagBits = 0;                                                             // 0x004708b2
    if( target && ( target->getType() & SSShapeGroupObjectType ) )   // 0x004708b0..0x004708c8
-      target = (SimObject *) ssFindHighestPriorityChild( target );          // 0x004708cc
+   {
+      SimObject *child = (SimObject *) ssFindHighestPriorityChild( target );   // 0x004708cc
+      target = child;
+   }
    artilleryAmmoWarned = 0;                                                                 // 0x004708d3
 
    if( target && target->isRemoved() )                                       // 0x004708da..0x004708f2
       target = 0;                                                            // 0x004708f4
    else if( target == trackedTarget )                                           // 0x004708f8..0x00470900
       return;
 
    if( !target && trackedTarget )                                               // 0x00470906..0x00470912
       chatterTimer.reset();                                                      // 0x0047091a
 
    if( SimGame::get()->getManager( SimGame::SERVER ) != manager && testGhostBit( 1 ) )   // 0x0047091f..0x0047094c
    {
       SimGui::gHudReticleTargetChanged = SimGui::gHudReticleTargetChangedLatch = 1;         // 0x0047094e..0x00470956  B9 then B8
    }
 
    if( SimGame::get()->getManager( SimGame::SERVER ) == manager && testGhostBit( 1 ) && !target )   // 0x0047095c..0x0047098d
    {
       Point3F neutral;
       if( vehicleDefinition->isArtillery )                                              // 0x0047098f..0x0047099d
          neutral.set( 0, 0, 0 );                                             // 0x0047099f..0x004709ad
       else
          neutral.set( -0.17700000f, 0, 0 );                                  // 0x004709b3..0x004709c3, 0xbe353f7d
       scaleAndClampControlAxes( &neutral );   // 0x004709cf  vtable +0x118
       scaleControlAxesBackToInput();         // 0x004709d9  vtable +0x114
       setMaskBits( 0x20 );               // 0x004709e6
    }
 
    confirmedTarget = 0;                                                         // 0x004709ed
    if( SimGame::get()->getManager( SimGame::SERVER ) != manager )            // 0x004709f3..0x00470a07
       commandFlags.clear( 0x10000 );                                            // 0x00470a09
    trackedTargetId = 0;                                                           // 0x00470a15
 
    if( trackedTarget )                                                          // 0x00470a1b..0x00470a23
    {
       if( trackedTarget->getType() & SSDestroyedVehicleObjectType            // 0x00470a29..0x00470a3b
        || ( trackedTarget->getType() & SSStaticShapeObjectType          // 0x00470a3d..0x00470a51
          && ( ( (Vehicle *) trackedTarget )->parentByte & 2 ) ) )          // 0x00470a53..0x00470a5a
          trackedTargetId = trackedTarget->getId();                                   // 0x00470a5c..0x00470a65
 
       if( !trackedTarget->isRemoved() )                                         // 0x00470a6b..0x00470a7d
       {
          clearNotify( trackedTarget );         // 0x00470a87
          if( taskController && !orderFlags.test( SS_VEHICLE_ORDER_TASK_SUPPRESS ) )                                   // 0x00470a8c..0x00470aa5
             ssHcClearTaskOnTargetDeleted( taskController, trackedTarget );              // 0x00470aa7..0x00470aad
          if( SimGame::get()->getManager( SimGame::SERVER ) == manager )      // 0x00470ab2..0x00470ac6
          {
             TargeteurChangedEvent ev( this, 0 );                              // 0x00470ac8..0x00470b0d
             trackedTarget->processEvent( &ev );                                  // 0x00470b11..0x00470b19  vtable +0x20
          }
       }
    }
 
    targetDisplayName = 0;                                                     // 0x00470b20
    trackedTarget = target;                                                   // 0x00470b26
    SSTargetQuery494Reply query;                                              // 0x00470b2c..0x00470b4b
    query.type = SS_QUERY_TARGET_494;
    query.teamMask = 0;
    query.definitionBase = 0;
    query.displayText = 0;
    query.definitionBase = 0;
    query.ownerClientId = 0;
    if( trackedTarget && trackedTarget->processQuery( &query ) )        // 0x00470b4f..0x00470b6a
    {
       {
          DamageChangedEvent ev;                                                  // 0x00470b70..0x00470b9a, 0x451 RTTI
          ev.type       = SS_EV_DAMAGE_CHANGED;                               // 0x00470ba6
          ev.entering   = 1;                                                   // 0x00470bae
          trackedTarget->processEvent( &ev );                                     // 0x00470bb6..0x00470bbe  vtable +0x20
       }
       deleteNotify( trackedTarget );           // 0x00470bc9
       if( SimGame::get()->getManager( SimGame::SERVER ) == manager )         // 0x00470bce..0x00470be2
       {
          TargeteurChangedEvent ev( this, 1 );                                // 0x00470be4..0x00470c47
          trackedTarget->processEvent( &ev );                                     // 0x00470c4e..0x00470c56  vtable +0x20
       }
       else
       {
          if( ssTeamsHostile( teamMask, query.teamMask ) )                   // 0x00470c5e..0x00470c92
          {
             Sfx::Manager::Play( getManager(), IDSFX_ENEMY_SELECT );      // 0x00470c99..0x00470caf                                        // 0x00470caf
          }
          else
          {
             Sfx::Manager::Play( getManager(), IDSFX_FRIENDLY_SELECT );   // 0x00470cb6..0x00470ccc                                        // 0x00470ccc
          }
 
          if( query.objectTypeBytes.teamDisplayFlags & 0x02 )
          {
             Vehicle *v = static_cast<Vehicle *>( trackedTarget );
             targetDisplayName = v->getDisplayName( team );
          }
          else if( query.objectTypeBytes.stateDisplayFlags & 0x20 )
          {
             StaticShape *s = static_cast<StaticShape *>( trackedTarget );
... (30 more lines: git diff -W 7e8d4c9b1 2388a634c -- src/game/code/ssVehicleModule.cpp)
```

## 83. `WeaponArray::applyWeaponLoadout` 0x00496e18 (src/game/code/ssWeaponArray.cpp, 892 bytes, was DIFF)

2026-12-02 02:02, merge 2388a634c.
- WeaponArray::applyWeaponLoadout MATCH with a named render image local

```diff
@@ -735,116 +735,112 @@ static const Int32 SS_WA_HARD_POINT_KIND_INSTANCED = 4;   // restAngleKind 4: th
 static inline bool ssWaHardPointInstanced( const HardPoint &slot ) { return slot.mount.descriptor->restAngleKind == SS_WA_HARD_POINT_KIND_INSTANCED; }
 
 //---------------------------------------------------------------------------------------------
 // 0x00496e18 WeaponArray::applyWeaponLoadout( list ), 891 B, read whole.  list = { count byte, type ids },
 // the 13 bytes at wa+0xfd (applyLoadoutToAllMounts) or a caller's buffer (Vehicle::onRemove's
 // empty one).  One iteration per mount up to min( count, [wa+0x60] ), the bound re-read per pass.
 //---------------------------------------------------------------------------------------------
-// OPEN (pass 2, opus): the unmount-notice test uses each register one step along from the original (old in eax there, ecx here; the isLocallyOwned bool chain dl/cl there, cl/al here), 264 of 277; the code before it is identical.  --probe: `(void) o2;` after the client arm gives 266 but spills; reusing `obj` for the client lookup (obj = findObject(..)) makes the notice match except `old` (edx) but spills obj (266, 904 B).  Tried, no change: o2 declared at loop and function scope, o2 as Vehicle *, `old != NULL && w == NULL && vehicle != NULL`; earlier: nested if, operand orders.
-// OPEN (pass 3, opus): unchanged, 265/277 (264).  Bytes-first gives this body (getType copied to a slot both times, o2 in EAX
-// for the client arm, the notice reloading old and vehicle).  `live --against`: every named candidate has the original's
-// register; only the notice's temporaries differ (old EAX, vehicle ECX/EAX, the bools DL/CL in the original).  Tried, all the
-// same output: o2 as a Vehicle *, the two client tests nested, the client arm as `static inline void ssWaClearCloakMaterial(
-// SimObject *owner )` over the findObject result, the notice as `if( old && !w ) { if( vehicle && vehicle->isLocallyOwned() ) .. }`
-// and `if( old && !w && vehicle ) { if( vehicle->isLocallyOwned() ) .. }` and with `!= 0`/`== 0`, isServer inlined into the call.
 //@WRITTEN 0x00496e18 WeaponArray::applyWeaponLoadout
 void WeaponArray::applyWeaponLoadout( const UInt8 *list )
 {
    // 0x00496e24..0x00496e5a  obj = getManager()->findObject( [wa+0xe8] ); vehicle = obj iff its +0x48
    // carries 0x200.
    SimObject *obj     = getManager()->findObject( ownerVehicleId );
    Vehicle *vehicle = 0;
    if( obj && ( (UInt32) obj->getType() & 0x200 ) )
       vehicle = (Vehicle *) obj;
 
    // The bound is re-read per pass (0x00497159..0x00497175 `cmp ebp,min ; jl`).
    for( Int32 i = 0;
         i < ( ( (Int32) list[ 0 ] < mounts.size() ) ? (Int32) list[ 0 ] : mounts.size() );
         i++ )                                                  // 0x00497157 / 0x00497158
    {
 
       if( ssWaMountedItemStateByte( &mounts[ i ] ) == list[ i + 1 ] )              // 0x00496e7c..0x00496e85
          continue;
 
       Weapon *w = 0;                                  // 0x00496e8b
       if( list[ i + 1 ] )
       {
          w = new Weapon( list[ i + 1 ] );                        // 0x00496e98 new(0x260), 0x00496eaa ctor
          if( ssWaHardPointInstanced( mounts[ i ] ) )                   // 0x00496ec1..0x00496ed3
             ssWeaponMarkInstanced( w );                        // 0x00496ed7  (no null test)
          getManager()->addObject( w );                                  // 0x00496ee3  [mgr vtbl+0x5c]
          ssWeaponSetVehicleId( w, ownerVehicleId );           // 0x00496eee
          ssWeaponRegisterMountCallbackEntry( w, subsystemStateBlock );   // 0x00496efb
          ssScaledInstanceReparent( w, (SSScaledInstanceRecord *) scaledInstanceRecord );   // 0x00496f08
       }
 
       const bool isServer = ssWaIsServer( this );                // 0x00496f0d..0x00496f24
       Weapon *old;                                   // written by ssWaSetMountedItem on its true paths only
       if( ssWaSetMountedItem( &mounts[ i ], w, &old, isServer, obj ) )  // 0x00496f44
       {
          if( old )                                             // 0x00496f55
          {
             SimSet::removeObject( old );                   // 0x00496f5f  0x0058e4b8 (direct)
             ssWeaponRemoveMountCallbackEntry( old, subsystemStateBlock );   // 0x00496f6e
             ssWeaponSetVehicleId( old, 0 );                    // 0x00496f79
             getManager()->deleteObject( old );                          // 0x00496f85  markForDelete
             // The mount's damage entry and its REGION go with the weapon (`lea edx,[ebp+0x38]`, ebp
             // the mount index).  Without it a ghost kept a region per weapon the server had shed,
             // and the drain field ([Damage+0x18]*2 bits) read wider than the server wrote it.
             if( damageEC )                                 // 0x00496f92
                damageEC->removeEntryByCode( i + 0x38 );   // 0x00496f94 / 0x00496f97
          }
          if( w )                                               // 0x00496f9c
          {
             addObject( w );                                // 0x00496faa  [wa vtbl+0x5c]
             ssWeaponSetVehicleId( w, ownerVehicleId );        // 0x00496fb5
             ssWeaponRegisterMountCallbackEntry( w, subsystemStateBlock );   // 0x00496fc2
             if( damageEC )                                 // 0x00496fcf
                ssDamageCreateWeaponMountNode( this, i, w );    // 0x00496fd7, EAX/EDX/ECX
             if( ammoMultiplier != 1 )                    // 0x00496fe2
                scaleMountAmmoCapacity( ammoMultiplier, w );   // 0x00496fed  0x00498a3c
             if( !ssWaIsServer( this ) )                          // 0x00496ff2..0x00497006
             {
                // ROUND 38 CD: the CLIENT arm, which the old code read and dropped.  The vehicle is
                // looked up again, its type word copied (0x00497016..0x00497023 `test dh,0x2`, no
                // null test, as shipped), and on an effect-flagged vehicle the byte +0x239 of its
                // [+0x598] object's material-override byte is cleared -- 0x0048416c;
                // which detachAllParts 0x00473d08 calls on the same object under the same bit.
                SimObject *o2 = getManager()->findObject( ownerVehicleId );
                if( ( o2->getType() & 0x200 )                   // 0x00497026
                    && ( (Vehicle *) o2 )->cloakBitSet() )   // 0x00497028..0x0049703f
-                  ( (Vehicle *) o2 )->clientRenderImage->clearMaterialOverrideActive(); // 0x00497041 / 0x00497047
+               {
+                  VehicleRenderImage *image = ( (Vehicle *) o2 )->clientRenderImage;
+                  image->clearMaterialOverrideActive();          // 0x00497041 / 0x00497047
+               }
             }
          }
          // 0x0049704c..0x00497106  THE UNMOUNT NOTICE: an item came off, none went on, and the
          // vehicle is this client's own ([+0x5d8] bit 0) -> post a 0x24-byte SimMessageEvent
          // (vtable 0x006c8b68, type 0x401) with message 5 through the vehicle's +0x54
          // postCurrentEvent.  ssAiManeuverB.cpp:1397 posts the same class the same way.
          if( old && !w && vehicle && vehicle->isLocallyOwned() )   // 0x0049704c..0x00497087
          {
             SimMessageEvent::post( vehicle, 5 );               // 0x00497097 new(0x24), 0x004970f4, 0x00497103 [vtbl+0x54]
          }
       }
       else if( w )                                             // 0x00497108
       {
          ssWeaponRemoveMountCallbackEntry( w, subsystemStateBlock );   // 0x00497114
          ssWeaponSetVehicleId( w, 0 );                         // 0x0049711d
          // 0x00497122..0x0049714a  printf( "Can't mount %s on this hard point of %s" (ds:0x006daec0),
          // tagToString( type+0xa0 ), [obj+4] ) -- [obj+4] is SimObject::objectName in this tree.
          Console->printf( "Can't mount %s on this hard point of %s",
                           SimTagDictionary::getString( w->typeDefinition->longNameTag ),
                           obj->getName() );
          getManager()->deleteObject( w );                               // 0x00497152  markForDelete
       }
    }
 
    if( vehicle )                                               // 0x0049717b..0x00497181
       vehicle->getVehicleDefinition();   // 0x00497187
 }
 
 
 //---------------------------------------------------------------------------------------------
 // THE MOUNT SUMMARY ON THE WIRE.
 //---------------------------------------------------------------------------------------------
 
 // 0x00497194, 53 B: the count byte, then each slot's state byte (0x004968f0).
... (1 more lines: git diff -W 7e8d4c9b1 2388a634c -- src/game/code/ssWeaponArray.cpp)
```

## 84. `Vehicle::OrderGuard::execute` 0x004ae39c (src/game/code/ssSquadCommand.cpp, 767 bytes, was DIFF)

2026-12-02 02:02, merge 2388a634c.
- OrderGuard::execute MATCH with a named UInt8 active; OPEN lines for 1-6

```diff
@@ -1283,112 +1281,102 @@ enum SSCaGuardChatter
 
 extern "C" __declspec(dllimport) unsigned long __stdcall GetTickCount( void );   // 0x006c5d92
 
-// OPEN: 226/232 layout. The end: the original loads owner into edx and computes `group == 0` in eax (sete al), ours the reverse;
-// tried: --probe, !group, (bool), ?:, getTaskController(), a task local, a static inline setter taking the vehicle.
 //@WRITTEN 0x004ae39c Vehicle::OrderGuard::execute
 void Vehicle::OrderGuard::execute( Int32 arg )
 {
    owner->setTrackedTarget( 0 );                                        // 0x004ae3ac
 
    if( targetId == 0 )
    {
       if( owner->taskController->stamps.taskType != AiTaskCyclingMembers
           && ( arg == 0 || arg != memberIndex ) )
       {
          memberIndex = GetTickCount();
          ssRetargetTaskToPoint( owner->taskController, &point, owner->gaitMode, memberIndex );   // 0x004ae400
          owner->taskController->flags.active = 1;                       // 0x004ae40e
          if( !chatterFlags.test( GuardChatterSaid ) )
             owner->maybePostRandomChatMessage( ChatGuardPointOrdered, 2, 1.0f, 2.0f, 0 );   // 0x004ae431
          esPlaceNavMarker( owner, false, false, Point2F( point.x, point.y ) );   // 0x004ae45d
          chatterFlags.set( GuardChatterSaid );                                         // 0x004ae462
       }
       else if( owner->taskController->stamps.taskType == AiTaskCyclingMembers && arg == memberIndex )
          owner->maybePostRandomChatMessage( ChatGuardNextTarget, 2, 1.0f, 2.0f, 0 );   // 0x004ae4a5
       return;
    }
 
    SimObject *target = owner->getManager()->findObject( (SimObjectId) targetId );   // 0x004ae4ba, vtbl +0x68
    if( target == 0 || BitSet32( owner->type ).test( SSDestroyedVehicleObjectType ) )
    {
       lastGroupId = 0;                                                  // 0x004ae4dc
       memberIndex = 0;
       ssVehicleDeleteOrder( owner, this );
       return;
    }
 
    SimSet *group = dynamic_cast<SimSet *>( target );                    // 0x004ae50d __DynamicCast
    if( group != 0 )
    {
       if( group->size() == 0 )                                          // 0x004ae51f
       {
          lastGroupId = 0;
          memberIndex = 0;
          ssVehicleDeleteOrder( owner, this );
          return;
       }
 
       if( group->getId() != lastGroupId )                               // 0x004ae53f
       {
          if( !chatterFlags.test( GuardChatterSaid ) )
             owner->maybePostRandomChatMessage( ChatGuardGroupOrdered, 2, 0.67f, 2.0f, 0 );   // 0x004ae568
          chatterFlags.set( GuardChatterSaid );
          lastGroupId = group->getId();                                  // 0x004ae575
          memberIndex = ssVehicleFindNearestSetMember( owner, group );   // 0x004ae57d
          if( memberIndex == -1 )
          {
             lastGroupId = 0;
             memberIndex = 0;
             ssVehicleDeleteOrder( owner, this );
             return;
          }
          target = (*group)[ memberIndex ];                              // 0x004ae5a9
       }
       else if( owner->taskController->stamps.taskType == AiTaskCyclingMembers )
       {
          memberIndex++;                                                 // 0x004ae5c5
          memberIndex = memberIndex % group->size();                     // 0x004ae5c8..0x004ae5d1
          target = (*group)[ memberIndex ];
          owner->maybePostRandomChatMessage( ChatGuardNextTarget, 1, 1.0f, 2.0f, 0 );   // 0x004ae5f5
       }
       else
          target = (*group)[ memberIndex ];                              // 0x004ae602
    }
    else if( arg != 0 && arg == target->getId() )                        // 0x004ae607
    {
       owner->maybePostRandomChatMessage( ChatGuardNextTarget, 1, 1.0f, 2.0f, 0 );   // 0x004ae62b
       return;
    }
 
    owner->taskController->setTargetObject( target, &Point3F( 0.0f, 0.0f, 0.0f ), target->getId() );   // 0x004ae657
 
    {
       SSAiTaskOwner *task = owner->taskController;                      // 0x004ae65f
       Int32 gait = owner->gaitMode;                                     // 0x004ae665
       if( task->targetBlock.target == 0 )                               // 0x004ae66e
          task->nav.throttleIndex = gait;                                // 0x004ae672
    }
-   // OPEN (pass 1, opus): class 3, 218/232 (226 layout, 765 of 767 bytes: the 2 bytes are `mov eax,edx` before the last call).
-   // The original holds owner in EDX over the last two statements and builds the bool in AL (`sete al`, `mov eax,edx` for the
-   // call); ours owner in EAX, the bool in DL.  --shapes --climb: nothing.  Tried: `!group`, `group == 0` unparenthesised,
-   // `group ? false : true`, `( group == NULL )`, `this->owner` for the call (all no change).
-   // OPEN (pass 2, opus): the original builds owner (EDX) before the bool (AL), as an inline's arguments taking the bool first
-   // would: `static inline void setTaskActive( bool active, Vehicle *vehicle ) { vehicle->taskController->flags.active = active; }`
-   // called `setTaskActive( group == 0, owner );` gives 231/232 layout but 768 bytes (the call then reloads owner, the original
-   // reuses EDX: `mov eax,edx`); taking `SSAiTaskOwner *` 229; the (Vehicle *, bool) order 226; the call inside the same inline,
-   // either order, 226; a `Vehicle *vehicle = owner;` local 226.  Not kept (bytes away from the original's, a made-up helper).
-   owner->taskController->flags.active = ( group == 0 );                // 0x004ae686
+   UInt8 active = ( group == 0 );
+   owner->taskController->flags.active = active;                // 0x004ae686
    ssDeleteAttachedObject( owner );                                     // 0x004ae68e
 }
 
 
 //---------------------------------------------------------------------------------------------
 // 0x004ae69c.  Drop the ONE existing Attack order this one supersedes, then append.
 //
 // THE SCAN START IS READ ONCE (esi = [owner+0x760] at 0x004ae6a4) AND THE END IS RE-READ EVERY
 // PASS (0x004ae739..0x004ae74b).  An entry matches when it is kind 2 and either names the same
 // target, or this order names NO target and the entry names the vehicle's current tracked target.
 // The first match is freed with plain operator delete (no destructor: the class has none), the
 // tail is memmove'd down, the count drops only if positive, and the scan stops.  Returns true.
 //---------------------------------------------------------------------------------------------
 //@WRITTEN 0x004ae69c Vehicle::OrderAttack::accept
```

## 85. `SimGui::HudDlgPrefPopUp::onMessage` 0x0052b270 (src/game/code/ssHudDlgPrefPopUp.cpp, 323 bytes, was DIFF)

2026-12-02 00:21, merge 7e8d4c9b1.
- HudDlgPrefPopUp::onMessage: name the playback bool (MATCH); OPEN lines

```diff
@@ -140,47 +140,42 @@ bool HudDlgPrefPopUp::onAdd()
 //@WRITTEN 0x0052b25c SimGui::HudDlgPrefPopUp::onWake
 void HudDlgPrefPopUp::onWake()
 {
    Parent::onWake();
    populateKeyMapList();
 }
 
-// OPEN (pass 2, opus): 95/98; the playback bool is in eax in the original, ecx in ours. tried: `== false` body,
-// `!= 0`, `else {` after the return, a named psc and a named bool, break for return message, a default arm.
-// OPEN (pass 3, opus): 95/98.  The matched sites of ssIsPlaybackView (0x0040b987, 0x0045a6a9) test isServer in AL and the owner
-// through EDX/ECX; here the original tests it in DL with the owner through EAX/EDX, the bool in EAX (ours ECX).  Tried: the arm
-// as `if( !..->ssIsPlaybackView() ) { body } return message;` with and without a psc local (90, 86); --probe: no hit.
-// OPEN (pass 4, opus): 95/98.  Read from the bytes first: the switch, both arms' calls and strings are ours; the PSC goes to EDI in
-// both, then isServer DL, owner EAX, mode EDX, and the inline's bool EAX in the original where ours takes ECX (the least recently
-// used scratch register; the matched site 0x00407314 with the PSC in EAX gets ECX).  No new form tried beyond the lines above.
+// The playback test names its bool (`bool playback = ..; if( playback )`): the inline's result is a candidate the colouring
+// gives EAX, where the bare test made it a statement temporary in the round's ECX (ssm alloc --scratch).
 //@WRITTEN 0x0052b270 SimGui::HudDlgPrefPopUp::onMessage
 DWORD HudDlgPrefPopUp::onMessage(SimObject *sender, DWORD message)
 {
    switch (message) {
    case HudPrefsKeymapCombo: {
       ssOptCreateActionMaps();
       HudComboBox *combo = (HudComboBox *)findControlWithTag(HudPrefsKeymapCombo);
       GuiTextList *list = combo->getContentTextList();
       const char *selection = list->getSelectedText();
       if (selection && *selection) {
          Console->setVariable("$client::InputConfig", list->getSelectedText());
          Console->evaluate("exec(strcat(\"keymaps\\\\\", $client::InputConfig));", true);
       }
       ((ActionCoordinator *)ssPdFindHudObject(manager))->mapDefaultBindings();
       return message;
    }
    case HudPrefsModifyInputButton: {
-      if (((PlayerPacketStreamClient *)manager->findObject(PlayerPSCId))->ssIsPlaybackView())
+      bool playback = ((PlayerPacketStreamClient *)manager->findObject(PlayerPSCId))->ssIsPlaybackView();
+      if (playback)
          return message;
       Console->setBoolVariable("$Gui::InputConfigFromSim", true);
       Console->evaluate("GoToShellRes();", false);
       if (gCampaignRoster.saveGameLoaded)
          Console->setBoolVariable("$Gui::DoNotLosePause", true);
       Console->setVariable("$Gui::ModifyInputConfig", Console->getVariable("$client::InputConfig"));
       root->onMessage(NULL, HudPrefsInputConfigGui);
       return message;
    }
    }
    return Responder::onMessage(sender, message);
 }
 
 //@WRITTEN 0x0052b3b4 SimGui::HudDlgPrefPopUp::onRemove
```

## 86. `Turret::initVehicleComponentsAndNodes` 0x0044453c (src/game/code/turret.cpp, 677 bytes, was DIFF)

2026-12-01 23:05, merge 33478658c.
- Turret::initVehicleComponentsAndNodes matches: shape, head and mask locals

```diff
@@ -536,121 +536,113 @@ bool Turret::processArguments( int argc, const char **argv )
 //---------------------------------------------------------------------------------------------
 // 0x00444420, 284 B.  With a shape instance the turret joins set 0xc; on the SERVER it then gets its subsystems: the damage component
 // at 100/100, the sensor bound to component 0x19b with a full detail scale, the reactor (0xe6) and the shield (1), the shield's
 // drain pointed at the reactor and the target, and the reactor's spawn sound latch.  Every turret runs the node bring-up; the
 // server also loads the targeting Bayes net named by the fire-net string.
 //@WRITTEN 0x00444420 Turret::initVehicleAfterShapeBind
 void Turret::initVehicleAfterShapeBind()
 {
    if( shapeInstance )                                         // 0x00444428..0x00444430
    {
       addToSet( (SimObjectId) 0xc );                           // 0x00444436..0x0044443d
       if( SimGame::get()->getManager( SimGame::SERVER ) == manager )   // 0x00444442..0x00444456
       {
          damageComponent.maxHits = 100.0f;                     // 0x0044445c  +0xefc
          damageComponent.curHits = 100.0f;                     // 0x00444466  +0xf00
          sensorRecord.bindSensor( 0x19b, &damageComponent );   // 0x00444470..0x00444481
          float full = 1.0f, floor = 0.01f, ceiling = 1.0f;     // [esp] [esp+4] [esp+8]
          sensorRecord.detailScale = max( floor, min( full, ceiling ) );   // 0x00444486..0x004444c6  stdlib.h's reference-returning templates
          reactorRecord.bindReactorEntry( 0xe6, 0 );            // 0x004444cc..0x004444db
          shieldRecord.bindShield( 1, 0 );                      // 0x004444e0..0x004444ef
          shieldRecord.setSinkAndSource( &reactorRecord, &currentTarget );   // 0x004444f4..0x004444fe
          playRemoteVehicleSpawnSound();                        // 0x00444503
       }
    }
    initVehicleComponentsAndNodes();                            // 0x0044450a
    if( SimGame::get()->getManager( SimGame::SERVER ) == manager )   // 0x00444511..0x00444525
       bindTargetingBayesNets( fireNetName );                   // 0x00444527..0x0044452f
 }
 
 //---------------------------------------------------------------------------------------------
 // 0x0044453c, 680 B (Ghidra "initVehicleComponentsAndNodes").  Resets the run state (flags 0x4 | 0x100, no target, no component
 // transform), arms the five timers, then, WITH a shape instance: collects the nodes "head0" .. "headN"-style (the first is looked up as
 // "head0" and its transform becomes the component transform; then "head", "head0", "head1" ... each node takes the component transform
 // and so do its children), switches them on, finds the "coll0" detail, and starts the deploy thread at sequence 0 when the shape has
 // sequences (the nodes go inactive otherwise).  The weapon slots are built from the definition's hard points and the loadout applied
 // to every mount; on the SERVER the mounted items are cleared and re-posted from the mount weapon ids, the sensor mode follows flag
-// OPEN (pass 4, opus): 183/189 (layout 183): sweep d chain kept (`if( ( shape = shapeInstance ) != 0 )`, findNode( "head0" ) inline in getNode); sweep e (`char head0[] = "head0";`, namedstring) refused, the literal is in the pool at ds:0x006ccf6a.  Left: the clear zero in ecx (orig eax), getNode base in ecx (orig edx), the team byte through dl (orig al).
-// OPEN (pass 3, opus): 178/189 (layout 178), 677 bytes, the original's length.  Pass 3: `int node` (the Vector<int> element type; an Int32 node bound push_back's const int & to a temporary slot).  Left: `first` is kept in esi (ours: edx) and the server tail copies the team byte through al (ours dl).  Tried, pass 3: `int first` (+0), a NodeInstance *head local (-15), --probe: (void) first after its use +1 only.  Pass 2: the while( ( node = findNode( name ) ) != -1 ) loop, push_back( node ); `vFE4.increment(); vFE4.last() = node;` (137), push_back in the for loop (151).  Pass 1: --probe, node/first/i declared at function top, node reused for head0.
-// OPEN (pass 2, opus): 157/189 (layout 172), 684 bytes against 677.  Pass 2: the head loop as `while( ( node = findNode( name ) ) != -1 )` (the original tests at the bottom, `inc eax ; jne`) and `vFE4.push_back( node )` (the original keeps &vFE4 in esi across increment and the store).  Left: push_back's const reference makes ours copy node (ebp) to a stack slot and store from it (the original stores ebp directly, frame 8 not 12), and `first` is not kept in esi.  Tried: `vFE4.increment(); vFE4.last() = node;` (137), push_back in the for loop (151).  Pass 1: --probe, node/first/i declared at function top, node reused for head0.
-// OPEN (pass 5, opus): bytes-first agrees with the body; all three hunks are ours one scratch register ahead (vFE4's zero ECX for
-// EAX right after the last timer's `xor edx,edx`).  Tried: `ESShapeInstance *shape = shapeInstance; if( shape )` (180), the same
-// assigned then tested (180), `vFE4.setSize( 0 )` (697 B), the last timers' `false`/`0` and default startScale (no change).
-// OPEN (pass 6, opus): unchanged, 183/189.  The zero temporaries rotate EAX, EDX, ECX, EAX, EDX in both up to componentTransform;
-// the original's next one (vFE4's count) is EAX where ours continues with ECX: one hidden temporary in ECX between them in the
-// original.  Tried (each alone): `currentTarget = NULL`, `setTarget( 0 )` (158), `hasTarget = false`, `currentAngleBits =
-// targetAngleBits = 0` (162) and reversed (163), `componentTransform = NULL`: no other change helps.
 //@WRITTEN 0x0044453c Turret::initVehicleComponentsAndNodes
 void Turret::initVehicleComponentsAndNodes()
 {
    stateFlags = 0;                                             // 0x00444544
    stateFlags.set( TurretHoldPosition );                       // 0x0044454c
    stateFlags.set( TurretUseActiveRadar );                     // 0x00444553
    currentTarget = 0;                                          // 0x0044455d
    hasTarget = 0;                                              // 0x00444565
    currentAngleBits = 0;                                       // 0x0044456c
    targetAngleBits = 0;                                        // 0x00444579
    componentTransform = 0;                                     // 0x0044457f
    mountTeardownTimer.set( mountTeardownInterval, true, 0.0f );   // 0x00444585..0x00444595
    firingSolutionTimer.set( firingSolutionInterval, true, 0.0f ); // 0x0044459a..0x004445aa
    aiEvaluateTimer.set( aiEvaluateInterval, true, 0.0f );     // 0x004445af..0x004445bf
    ghostRefreshTimer.set( ghostRefreshInterval, true, 0.0f ); // 0x004445c4..0x004445d4
    spareTimer.set( spareInterval, false, 0.0f );              // 0x004445d9..0x004445e9
 
-   ESShapeInstance *shape;
-   if( ( shape = shapeInstance ) != 0 )                                                 // 0x004445f4
+   ESShapeInstance *shape = shapeInstance;
+   if( shape )                                                 // 0x004445f4
    {
       vFE4.clear();                                            // 0x004445fc..0x00444604  the count word alone
-      componentTransform = shape->getNode( shape->getShape().findNode( "head0" ) )->fpTransform;   // 0x00444611..0x0044461b
+      TS::ShapeInstance::NodeInstance *head = shape->getNode( shape->getShape().findNode( "head0" ) );
+      componentTransform = head->fpTransform;                  // 0x00444611..0x0044461b
       char name[ 6 ] = "head ";                                // 0x00444621..0x00444631  the hidden image ds:0x006cce9c
       name[ 4 ] = 0;                                           // 0x00444636
       int node;
       while( ( node = shape->getShape().findNode( name ) ) != -1 )   // 0x0044463b, 0x0044469c..0x004446a9
       {
          vFE4.push_back( node );                               // 0x0044463d..0x0044465c  count + 1, resized when it passes the size
          TS::ShapeInstance::NodeInstance *instance = shape->getNode( node );   // 0x00444660..0x00444668
          instance->fpTransform = componentTransform;           // 0x0044466a..0x00444670
          for( TS::ShapeInstance::NodeInstance *child = instance->fpChild; child; child = child->fpNext )   // 0x00444672..0x00444687
             child->fpParentTransform = componentTransform;     // 0x00444679..0x0044467f
          if( name[ 4 ] == 0 )                                  // 0x00444689
             name[ 4 ] = '0';                                   // 0x00444691
          else
             name[ 4 ]++;                                       // 0x00444698
       }
       setComponentNodeVisibility( true );                      // 0x004446ab..0x004446af
       collisionDetail = shape->getShape().findDetail( "coll0" );   // 0x004446b4..0x004446c1  ds:0x006ccf70
       if( shape->getShape().fSequences.size() )                // 0x004446c7..0x004446cd
       {
          if( !shape->threadCount() )                           // 0x004446d1..0x004446d6
             deployThread = shape->CreateThread();              // 0x004446da..0x004446df
          deployThread->SetSequence( 0, 0.0f, true );           // 0x004446e5..0x004446f1
          deployThread->setTimeScale( 1.0f );                   // 0x004446f6..0x004446fc
          deployThread->SetPosition( 0.0f );                    // 0x00444703..0x00444705
          shape->animateRoot();                                 // 0x0044470a..0x0044470c
          shape->commitDetailLevelAndUpdate();                  // 0x00444711..0x00444713
       }
       else
       {
          setComponentNodeVisibility( false );                  // 0x0044471a..0x0044471e
          deployThread = 0;                                     // 0x00444723..0x00444725
       }
       weaponArray->buildWeaponSlotsFromInventory( definition->hardPoints );   // 0x0044472b..0x0044473a
       ssWeaponArrayApplyLoadoutToAllMounts( weaponArray, (UInt32) shapeInstance, (ESDamage *) &esDamage,
                                             getId(), &reactorRecord );   // 0x0044473f..0x00444761
       if( SimGame::get()->getManager( SimGame::SERVER ) == manager )   // 0x00444761..0x00444775
       {
          weaponArray->deleteAllMountedItems();                 // 0x00444777..0x0044477d
          for( Int32 i = 0; i < definition->mountCount; i++ )   // 0x00444782..0x004447a6
             postComponentMountEvent( i, mountRecords[ i ].weaponTypeId );   // 0x0044478c..0x00444792
          // 0x004447a8..0x004447c2
          sensorRecord.setModeAndRefresh( stateFlags.test( TurretUseActiveRadar ) ? 0 : 1 );
-         sensorRecord.ownTeamMask = teamMask;                  // 0x004447c7..0x004447cd
+         UInt8 mask = teamMask;
+         sensorRecord.ownTeamMask = mask;                      // 0x004447c7..0x004447cd  (a byte local, as setTeamMask)
       }
    }
... (8 more lines: git diff -W ea3080bad 33478658c -- src/game/code/turret.cpp)
```

## 87. `SimGui::HudManager::addHudElement` 0x0050bba4 (src/engine/SimGui/code/ssHudManager.cpp, 409 bytes, was DIFF)

2026-12-01 23:05, merge 33478658c.
- HudManager::addHudElement matches through a HudMtrCtrl::setWatchedVehicle inline

```diff
@@ -254,105 +254,92 @@ void SimGui::HudManager::eventSetNotifiedRefs( Vehicle *vehicle )
 //---------------------------------------------------------------------------------------------
 // 0x0050b988, 537 B.  The HUD cursor: off releases the mouse and gives the watched vehicle focus
 // back, on takes it away and opens the element preferences popup; either way every element is
 // told (its slot +0x108 with visible == 1).
 //@WRITTEN 0x0050b988 SimGui::HudManager::setClientCursorVisible
 void HudManager::setClientCursorVisible( Int32 visible )
 {
    if( visible == m_cursorVisible )                        // 0x0050b993..0x0050b99b
       return;
    m_cursorVisible = visible;                              // 0x0050b9a1
 
    HudMtrSelectPopUp *popup = dynamic_cast<HudMtrSelectPopUp *>(
       findControlWithTag( ElementTable[ SS_HUD_SELECT_POPUP_ELEMENT_ID ].tag ) ); // 0x0050b9a7..0x0050b9d6
    if( !visible )                                             // 0x0050b9d8
    {
       if( popup && popup->isHudShown() )                   // 0x0050b9e0..0x0050b9ee  slot +0x118
          hideHudElement( SS_HUD_SELECT_POPUP_ELEMENT_ID );     // 0x0050b9f2..0x0050b9f9
       root->mouseUnlock();                                    // 0x0050b9fe..0x0050ba04
       Console->evaluate( "clientCursorOff();", false );       // 0x0050ba09..0x0050ba19  ds:0x006f0a70
       if( m_watchedVehicle )                                      // 0x0050ba1e..0x0050ba26
          SimGainFocusEvent::post( m_watchedVehicle );             // 0x0050ba2c..0x0050ba85  slot +0x54
    }
    else
    {
       Console->evaluate( "clientCursorOn();", false );        // 0x0050ba8d..0x0050ba9d  ds:0x006f0a83
       if( m_watchedVehicle )                                      // 0x0050baa2..0x0050baaa
          SimLoseFocusEvent::post( m_watchedVehicle );             // 0x0050baac..0x0050bb17
       if( popup )                                            // 0x0050bb1a..0x0050bb1c
          popup->openHudElementPrefs( m_hudElementIds );       // 0x0050bb1e..0x0050bb30; by-value copy
    }
 
    for( Int32 i = 0; i < m_hudElementIds.size(); i++ )    // 0x0050bb35..0x0050bb97
    {
       HudMtrCtrl *meter = dynamic_cast<HudMtrCtrl *>(
          findControlWithTag( ElementTable[ m_hudElementIds[ i ] ].tag ) );   // 0x0050bb39..0x0050bb76
       if( meter )                                             // 0x0050bb79
          meter->setInteractive( visible == 1 );         // 0x0050bb7d..0x0050bb88  slot +0x108
    }
 }
 
 //---------------------------------------------------------------------------------------------
 // 0x0050bba4, 409 B.  Replace any element of the same group, build this one if it is not already a
 // child, then show or hide it by the 0x27b object's per-group byte and keep the popup on top.
 // The element is cast straight from findControlWithTag, the popup gets its own `control` local, and the class is created by AbstractTaggedClass::create
 // directly (Persistent::create, the inline over it, copies the name into esi).
-// OPEN (pass 2, opus): 131/140 (was 124/113 layout).  Left: the first dynamic_cast loads the vptr into edx (ours eax) and the
-// m_watchedVehicle copy goes through eax (ours edx, the table index then ecx).  Tried: `control = findControlWithTag(...)` inside
-// the cast (worse), meter declared before control, a cast on the second dynamic_cast: no change.
-// OPEN (pass 3, opus): 131/140; the bytes-first reading gives our body (one esi object local through both casts and the popup).
-// The two hunks are scratch rotation only (first cast's vptr edx, ours eax; the m_watchedVehicle copy eax, ours edx).  Tried:
-// `Control *popup` for the last block (119), `(SimObject *)` instead of static_cast, the cast inside the dynamic_cast, `ElementTable[
-// .. ].group == group` commuted, `m_isDeletable == true` (129); --shapes --climb --beam 3: nothing; alloc --solve: every named
-// candidate already has the original's register, no table change helps (150 compiles): a temporary, not the allocator.
-// OPEN (pass 4, opus): 134/140.  The first cast's operand is the findControlWithTag call itself (its result held in EAX while
-// ESI copies it pushes the vptr to EDX); the popup block declares its own `Control *control`.  Left: the m_watchedVehicle copy
-// in EDX (original EAX), the table index then ECX (original EDX).  Tried (each alone): `HudMtrCtrl *element` for the second cast
-// (132), `m_isDeletable != false`, `this->m_watchedVehicle`, a C cast on create (all 134, same output), setTag after
-// m_layoutElementId (131).
 //@WRITTEN 0x0050bba4 SimGui::HudManager::addHudElement
 void HudManager::addHudElement( Int32 id )
 {
    const Int32 group = ElementTable[ id ].group;              // 0x0050bbab..0x0050bbb3
    for( Int32 i = 0; i < m_hudElementIds.size(); i++ )    // 0x0050bbba..0x0050bbf1
    {
       if( group == ElementTable[ m_hudElementIds[ i ] ].group )                 // 0x0050bbc7..0x0050bbd7
          removeHudElement( m_hudElementIds[ i ] );           // 0x0050bbe3
    }
 
    HudMtrCtrl *meter = dynamic_cast<HudMtrCtrl *>( findControlWithTag( ElementTable[ id ].tag ) );
    if( !meter )                                                               // 0x0050bc2c..0x0050bc2e
    {
       SimObject *createdObject = static_cast<SimObject *>(
          Persistent::AbstractTaggedClass::create( ElementTable[ id ].className ) );                 // 0x0050bc34..0x0050bc47
       meter = dynamic_cast<HudMtrCtrl *>( createdObject );                     // 0x0050bc49..0x0050bc69, SimObject -> HudMtrCtrl
 
       // The shipped code dereferences this cast result even if create/cast returned null.
       if( meter->m_isDeletable )                                               // 0x0050bc6b..0x0050bc73
-         meter->m_watchedVehicle = m_watchedVehicle;                               // 0x0050bc75..0x0050bc7b
+         meter->setWatchedVehicle( m_watchedVehicle );                             // 0x0050bc75..0x0050bc7b
 
       meter->setTag( ElementTable[ id ].tag );                                 // 0x0050bc81..0x0050bc91
       meter->m_layoutElementId = id;                                          // 0x0050bc96
       manager->addObject( createdObject );                                     // 0x0050bc9c..0x0050bca6
       addObject( createdObject );                                              // 0x0050bca8..0x0050bcaf
       m_hudElementIds.push_back( (Hud::MeterType) id );                         // 0x0050bcb5..0x0050bcce
    }
 
    SimObject *prefs = manager->findObject( HmPrefsObjectId ); // 0x0050bcd2..0x0050bcdc  slot +0x68
    if( !prefs                                                 // 0x0050bcdf
        || static_cast<Hud::HudLayout *>( prefs )->elements[ ElementTable[ id ].group ].enabled ) // 0x0050bce3..0x0050bcfa
       showHudElement( id );                          // 0x0050bd00
    else
       hideHudElement( id );                          // 0x0050bd0b
 
    Control *control = findControlWithTag( ElementTable[ SS_HUD_SELECT_POPUP_ELEMENT_ID ].tag ); // 0x0050bd10..0x0050bd18, the popup
    if( control )                                              // 0x0050bd1f
    {
       objectList.removeStable( control );                     // 0x0050bd2a  0x0058ddd4
       objectList.pushBack( control );                         // 0x0050bd33  0x0058dcb8
    }
 }
 
 //---------------------------------------------------------------------------------------------
 // 0x0050bd40, 208 B.  The first entry equal to `id` decides: its control, if it is an element, is
 // erased from +0x260, removed, deleted and the tab list rebuilt; either way the walk ends there.
 //@WRITTEN 0x0050bd40 SimGui::HudManager::removeHudElement
```

## 88. `SimGui::HudMtrChatRecieve::processEvent` 0x005275f4 (src/game/code/ssHudMtrChatRecieve.cpp, 175 bytes, was DIFF)

2026-12-01 23:05, merge 33478658c.
- HudMtrChatRecieve::processEvent matches: the message read into a local

```diff
@@ -109,60 +109,47 @@ void HudMtrChatRecieve::onRemove()
 // 0x005275a0, 83 B: picks the window size preset (0..2; anything else is refused) and re-applies it -- the same three calls as the
 // toggle in processEvent below.  The setHudChatDisplayType console command is its caller.
 //@WRITTEN 0x005275a0 SimGui::HudMtrChatRecieve::setViewModeAndRefresh
 bool HudMtrChatRecieve::setViewModeAndRefresh( Int32 mode )
 {
    if( mode < 0 || mode >= SS_HUD_MTR_CHAT_SIZE_PRESET_COUNT )     // 0x005275a3..0x005275aa
       return false;
    sizePresetIndex = mode;                                           // 0x005275b2
    setCanvasMeetsMinimumResolution( m_canvasMeetsMinimumResolution );   // 0x005275b8..0x005275c0
    setPositionFraction( m_positionFraction );                        // 0x005275c6..0x005275df
    saveLayoutSettings();                                             // 0x005275e5..0x005275e9
    return true;                                                      // 0x005275ef
 }
 
-// OPEN: 40 of 52 layout-blind: the type test is a one-case switch in the original (sub eax,0x401) and is now; the message is read into eax and the isShown byte into dl, where ours uses edx/cl, and the original loads this into eax (mov eax,ebx) BEFORE the sizePresetIndex = 0 store (zero through ecx, the arg zero through edx), ours stores first; tried: if vs switch
-// OPEN (pass 2, opus): 35/52, layout 40.  Tried: --probe (no hit); `if( m_isShown ) { ++..; if( >= COUNT ) {..} } else {..}`
-// (37 exact, 40 layout, not kept); `else if( ++sizePresetIndex >= COUNT )`; `HudMtrCtrl::setHudDisplayMode( 0 )` (35 layout);
-// `sizePresetIndex++; if( sizePresetIndex > COUNT - 1 )` with false/true args; a `const SimMessageEvent *msg` local in the
-// case and a C cast for the static_cast, each alone and with the others (none above 40 layout).
-// OPEN (pass 3, opus): 35/52 (40 layout), not re-run.  Read from the bytes: in both arms `this` goes to EAX before the
-// sizePresetIndex = 0 store and the argument after it (`mov eax,ebx; xor ecx,ecx; mov [ebx+0x300],ecx; xor edx,edx` and
-// `mov eax,ebx; xor edx,edx; mov [ebx+0x300],edx; mov edx,1`), as if the store were part of the call (an inline member
-// whose body is `sizePresetIndex = 0; setHudDisplayMode( mode );`).  No such inline in hudMtrChatRecieve.h or the HudMtr twins.
-// OPEN (pass 4, opus): 35/52 (40 layout).  Written again from the bytes it is this body, statement for statement; every
-// difference is a statement temporary's register, ours one step along (message EDX for EAX, m_isShown CL for DL, the
-// zero EAX for ECX, the count EDX for EAX), and `mov eax,ebx` hoisted above the store as the matched openHudElementPrefs
-// does.  Tried, all the same code: `break;` after the case, a C cast, the constant first, `m_isShown == false`, `else if(
-// ++sizePresetIndex >= .. )`, false/true args (all --combine'd); an `if` for the switch (39 layout), the two tests in one
-// `&&` (39), a nested one-case switch on the message (40); the toggle as an inline member called from the case (40).
 //@WRITTEN 0x005275f4 SimGui::HudMtrChatRecieve::processEvent
 bool HudMtrChatRecieve::processEvent( const SimEvent *event )
 {
    switch( event->type )
    {
       case SimMessageEventType:
-         if( static_cast<const SimMessageEvent *>( event )->message == IDACTION_TOGGLE_CHAT_DISPLAY )
+         Int32 message;
+         message = static_cast<const SimMessageEvent *>( event )->message;
+         if( message == IDACTION_TOGGLE_CHAT_DISPLAY )
          {
             if( !m_isShown )
             {
                sizePresetIndex = 0;
                setHudDisplayMode( 0 );
             }
             else
             {
                ++sizePresetIndex;
                if( sizePresetIndex >= SS_HUD_MTR_CHAT_SIZE_PRESET_COUNT )
                {
                   sizePresetIndex = 0;
                   setHudDisplayMode( 1 );
                }
             }
             setCanvasMeetsMinimumResolution( m_canvasMeetsMinimumResolution );
             setPositionFraction( m_positionFraction );
             saveLayoutSettings();
          }
    }
    return ::SimSet::processEvent( event );
 }
 
 //@WRITTEN 0x005276cc SimGui::HudMtrChatRecieve::findHitControl
```

## 89. `SimGui::HudMtrSelectPopUp::onAdd` 0x00527828 (src/engine/SimGui/code/ssHudMtrSelectPopUp.cpp, 262 bytes, was DIFF)

2026-12-01 23:05, merge 33478658c.
- HudMtrSelectPopUp::onAdd matches: the close box's extent size in a local

```diff
@@ -33,74 +33,61 @@ namespace SimGui
 //---------------------------------------------------------------------------------------------
 // 0x00527718, 272 B.  HudMtrCtrl() (0x00515abc), the two vtables, Point2I[2] at +0x2a8 (vector_new_ldtc_,
 // element constructor 0x005276c8), then the body: popup identity and manager element id, side padding,
 // close-box insets, per-resolution row extents, font tags and each resource set's width.
 //@WRITTEN 0x00527718 SimGui::HudMtrSelectPopUp::HudMtrSelectPopUp
 HudMtrSelectPopUp::HudMtrSelectPopUp()
 {
    tag = IDHUD_SELECT;                  // 0x0052774b
    m_layoutElementId = SS_HUD_SELECT_POPUP_ELEMENT_ID; // 0x00527755, ElementTable row 4
    m_isDeletable = false;                     // 0x0052775f
    m_closeBox = 0;                             // 0x0052776b
    m_paletteControl = 0;                       // 0x00527773
    m_sidePadding[ SS_HUD_LOW_RESOLUTION ] = SS_HUD_PREFS_LOW_SIDE_PADDING;
    m_closeBoxInset[ SS_HUD_LOW_RESOLUTION ] = SS_HUD_PREFS_LOW_VERTICAL_PADDING;
    m_sidePadding[ SS_HUD_HIGH_RESOLUTION ] = SS_HUD_PREFS_HIGH_SIDE_PADDING;
    m_closeBoxInset[ SS_HUD_HIGH_RESOLUTION ] = SS_HUD_PREFS_HIGH_VERTICAL_PADDING;
    m_preferenceRowExtent[ SS_HUD_LOW_RESOLUTION ].set(
       Console->getIntVariable( "$Localize::HudPrefExtent_LR", SS_HUD_PREFS_LOW_ROW_WIDTH ),
       SS_HUD_PREFS_LOW_ROW_HEIGHT );
    m_preferenceRowExtent[ SS_HUD_HIGH_RESOLUTION ].set(
       Console->getIntVariable( "$Localize::HudPrefExtent_HR", SS_HUD_PREFS_HIGH_ROW_WIDTH ),
       SS_HUD_PREFS_HIGH_ROW_HEIGHT );
    m_resourceSets[ SS_HUD_LOW_RESOLUTION ].fontTag = IDFNT_HUD_LOW_RES; // 0x005277e1
    m_resourceSets[ SS_HUD_HIGH_RESOLUTION ].fontTag = IDFNT_HUD_HIGH_RES; // 0x005277eb
    m_resourceSets[ SS_HUD_LOW_RESOLUTION ].extent.x =
       m_sidePadding[ SS_HUD_LOW_RESOLUTION ] * SS_HUD_PREFS_BORDER_SIDES +
       m_preferenceRowExtent[ SS_HUD_LOW_RESOLUTION ].x; // 0x005277f5..0x00527805
    m_resourceSets[ SS_HUD_HIGH_RESOLUTION ].extent.x =
       m_sidePadding[ SS_HUD_HIGH_RESOLUTION ] * SS_HUD_PREFS_BORDER_SIDES +
       m_preferenceRowExtent[ SS_HUD_HIGH_RESOLUTION ].x; // 0x0052780b..0x0052781d
 }
 
 //---------------------------------------------------------------------------------------------
 // 0x00527828.  Parent onAdd, create the close box and palette control, then add each to the
 // manager before adding it as a child of this popup.
 //@WRITTEN 0x00527828 SimGui::HudMtrSelectPopUp::onAdd
-// OPEN: 63/78, 260 of 262 bytes. Registers only: original keeps the new object in edi, computes the extent address in edx before the value load (closeBox half); ours uses eax. Tried: assignment-expression receiver `( m_closeBox = new ..)->`, local pointer, x/y stores, Point2I() temp, --probe.
-// OPEN (pass 2, opus): 63/78 unchanged.  Tried alone: `void setSquareExtent( Int32 size ) { extent.set( size, size ); }` in HudSimpleText::ResourceSet, called as `m_closeBox->m_resourceSets[ i ].setSquareExtent( m_preferenceRowExtent[ i ].y )` (same score).
-// OPEN (pass 3, opus): 63/78 unchanged.  `ssm live --against`: no occupant differs; both differences are inside statements:
-// set()'s address takes EAX in ours, EDX in the original (the value EAX, its copy ECX), and setTargetTag loads the tag before
-// m_closeBox in ours, after it in the original.  Tried: `( (HudCloseBox *) m_closeBox )->setTargetTag( tag )`,
-// `setTargetTag( (Int32) tag )` (no change), `setTargetTag( getTag() )` (62).
-// OPEN (pass 4, opus): 63/78 unchanged.  solve (75/78 at best, no MATCH): "<temp> must outrank this: 22.00 short": set()'s
-// value temporaries (prio 2) coloured before `this` (24), a reorder no source form gives.  Tried (each alone):
-// `extent = Point2I( y, y )` (54), `extent.x = extent.y = y` (56), four field stores (56), the two sets as
-// `for( int i = 0; i < 2; i++ )` (57); --shapes all,cacheunsafe --climb: nothing rises.
-// OPEN (pass 5, opus): 63/78 unchanged.  Read from the bytes first: the palette half (a member assigned, then the stores and the
-// manager's addObject through the new object's register, addObject( member ) reloaded) is ours exactly; the close-box half has
-// every scratch register one place on (address EDX, value EAX, copy ECX where ours has EAX, ECX, EDX), and setTargetTag's
-// receiver loaded before its argument: one extra temporary live early in the original.  No new form tried; `ssm similar`
-// shows no matched close-box setup to copy (HudMtrChatRecieve::onAdd shares only the head).
 bool HudMtrSelectPopUp::onAdd()
 {
    if( !Parent::onAdd() )
       return false;
 
    m_closeBox = new HudCloseBox;
-   m_closeBox->m_resourceSets[ 0 ].extent.set( m_preferenceRowExtent[ 0 ].y, m_preferenceRowExtent[ 0 ].y );
-   m_closeBox->m_resourceSets[ 1 ].extent.set( m_preferenceRowExtent[ 1 ].y, m_preferenceRowExtent[ 1 ].y );
+   Int32 size = m_preferenceRowExtent[ 0 ].y;
+   m_closeBox->m_resourceSets[ 0 ].extent.set( size, size );
+   size = m_preferenceRowExtent[ 1 ].y;
+   m_closeBox->m_resourceSets[ 1 ].extent.set( size, size );
    m_closeBox->setTargetTag( tag );
    manager->addObject( m_closeBox );
    addObject( m_closeBox );
 
    m_paletteControl = new HudPalModCtrl;
    m_paletteControl->m_resourceSets[ 0 ].extent = m_preferenceRowExtent[ 0 ];
    m_paletteControl->m_resourceSets[ 1 ].extent = m_preferenceRowExtent[ 1 ];
    manager->addObject( m_paletteControl );
    addObject( m_paletteControl );
    return true;
 }
 
 //---------------------------------------------------------------------------------------------
 // 0x00527afc, slot +0x100.  The hit area ends at the close-box row, not at the popup's full height.
 //@WRITTEN 0x00527afc SimGui::HudMtrSelectPopUp::containsPoint
```

## 90. `StaticShape::read` 0x004576cc (src/game/code/ssShapeObject.cpp, 1753 bytes, was DIFF)

2026-12-01 22:25, merge ea3080bad.
- StaticShape::read matches: one hasString for both name records; OPEN notes

```diff
@@ -2748,233 +2748,225 @@ enum StaticShapeSaveFlag
 enum StaticShapeSaveSlot
 {
    SaveSlotExplosion0 = 0x01,   // each bit: the slot's effect tag is positive, so its group follows
    SaveSlotExplosion1 = 0x02,
    SaveSlotExplosion2 = 0x04,
    SaveSlotFire0      = 0x08,
    SaveSlotFire1      = 0x10,
    SaveSlotFire2      = 0x20
 };
 
 //---------------------------------------------------------------------------------------------
 // read -- 0x004576cc, 1756 bytes. RE-TRANSCRIBED from the function's own bytes.
 //
 // Every one-byte flag is StreamIO::read(bool *) (inc/streamio.h:246): `tmp = 0 ; read(1,&tmp) ;
 // *d = tmp != 0`, and the inline's `strm_status == STRM_OK` (`mov eax,[esi+8] ; test ; sete`) is
 // evaluated and dropped at every site.  What the earlier transcription had wrong, all of it
 // changing the bytes consumed or the field written:
 //   * the class name goes through readCharString (0x00570ce0) into +0x344, the structure-script
 //     block's className, not readSTString into a private member;
 //   * the four bools after it are +0x604..+0x607 (the same four unpackUpdate fills);
 //   * each string is the ALTERNATIVE to its tag: flag set -> read(4,&len), and only len > 0
 //     replaces the string (new char[len+1], NUL at [len]); flag clear -> read(4,&tag).  There
 //     are no "scratch" floats;
 //   * slots 1..5 zero their third word on the else (0x00457b9a, be5, c30, c97, d02); slot 0 has
 //     no else;
 //   * version 7 reads TWO things, the bool +0x670 and four bytes into +0x66c (0x00457d86).
 // PS15: +0x684 is copied from SimShape::m_explosionTag (+0x21c); the single-member reads go
 // through StreamIO's typed inlines (read(UInt8*/Int32*/RealF*)), which is the shipped `lea eax,
 // [ebx+off] ; mov ecx,eax` shape; the Point3F and +0x710-group reads stay read(n, p), which is
 // the shipped `lea ecx,[ebx+off]` shape; the error line goes through CMDConsole::getLocked().
 //---------------------------------------------------------------------------------------------
-// OPEN: one hunk: the slot-4 arm's first read (+0x6c4) is `lea eax,[ebx+0x6c4]; mov edx,4; mov ecx,eax; mov eax,esi` in the original, `mov eax,esi; lea ecx,..; mov edx,4` here; tried: typed read(&x), sizeof form, pointer local (also hoisted above the if and used in the else), tags + 1, (void) slot4, slots tested directly in the if.
-// The original's form is the typed read (its code is slot 3's), cut off by the register cap: typed here it spills (frame -4,
-// 516 exact), and deleting the read of +0x674 OR +0x678 (both register temps) then gives every other instruction exactly;
-// deleting teamMask, m_replicatedValue, any slot read or a display-name tag read does not.  So the original has one fewer
-// candidate ranked above it among those two reads; non-const slot bools and a non-const or #defined `sl`: no change.
+// The two display-name records share one `hasString`: with a variable each, the slot-4 arm's typed read of +0x6c4 falls past
+// the 31-candidate register cap and spills.
 //@WRITTEN 0x004576cc StaticShape::read
 Persistent::Base::Error StaticShape::read( StreamIO &sio, int ver, int user )
 {
    // 0x004576e7: the parent (SimTSShape::read, the shipped 0x00692030) first; failure -> 3.
    if( Parent::read( sio, ver, user ) != Ok )
       return ReadError;                                          // 0x004576f0  eax = 3
 
    // 0x004576fc: +0x684 (the first slot's third) is COPIED from +0x21c before anything is read.
    // +0x21c is SimShape::m_explosionTag in this tree too (offsetof 0x21c, measured PS15), the tag
    // SimShape::read just took from the record; write (0x00457dbb) copies it back the other way.
    m_explosionEffectTags[0] = m_explosionTag;                                  // 0x00457702
    Int32 version;
    sio.read( sizeof( version ), (void *) &version );             // 0x00457712
 
    if( version > 4 )                                             // 0x00457718  jle
    {
       sio.read( &m_v5FlagA );                                    // 0x00457736  +0x362
       sio.read( &m_v5FlagB );                                    // 0x0045776d  +0x361
    }
 
    sio.read( &teamMask );         // 0x0045779c, straight in
    sio.readCharString( (char **) &m_structureScripts.className );     // 0x004577a7  +0x344
 
    sio.read( &m_state604 );                                      // 0x004577c5
    sio.read( &m_state605 );                                      // 0x004577fc
    sio.read( &m_state606 );                                      // 0x00457833
    sio.read( &m_state607 );                                      // 0x0045786a
 
    sio.read( &m_replicatedValue );       // 0x00457899
 
+   bool hasString;
+   sio.read( &hasString );                                       // 0x004578ac
+   if( hasString )                                               // 0x004578bc
    {
-      bool hasString;
-      sio.read( &hasString );                                    // 0x004578ac
-      if( hasString )                                            // 0x004578bc
+      Int32 len;
+      sio.read( sizeof( len ), (void *) &len );                  // 0x004578ca
+      if( len > 0 )                                              // 0x004578d2  jle
       {
-         Int32 len;
-         sio.read( sizeof( len ), (void *) &len );               // 0x004578ca
-         if( len > 0 )                                           // 0x004578d2  jle
-         {
-            delete [] displayNameText;                           // 0x004578db
-            displayNameText = new char[ len + 1 ];               // 0x004578e6
-            sio.read( len, (void *) displayNameText );           // 0x004578ff
-            displayNameText[ len ] = 0;                          // 0x0045790b
-         }
+         delete [] displayNameText;                              // 0x004578db
+         displayNameText = new char[ len + 1 ];                  // 0x004578e6
+         sio.read( len, (void *) displayNameText );              // 0x004578ff
+         displayNameText[ len ] = 0;                             // 0x0045790b
       }
-      else
-         sio.read( &displayNameTag ); // 0x00457922
    }
+   else
+      sio.read( &displayNameTag );                               // 0x00457922
 
+   sio.read( &hasString );                                       // 0x00457935
+   if( hasString )                                               // 0x00457945
    {
-      bool hasString;
-      sio.read( &hasString );                                    // 0x00457935
-      if( hasString )                                            // 0x00457945
+      Int32 len;
+      sio.read( sizeof( len ), (void *) &len );                  // 0x00457953
+      if( len > 0 )                                              // 0x0045795b  jle
       {
-         Int32 len;
-         sio.read( sizeof( len ), (void *) &len );               // 0x00457953
-         if( len > 0 )                                           // 0x0045795b  jle
-         {
-            delete [] preferredDisplayNameText;                  // 0x00457964
-            preferredDisplayNameText = new char[ len + 1 ];      // 0x0045796f
-            sio.read( len, (void *) preferredDisplayNameText );  // 0x00457988
-            preferredDisplayNameText[ len ] = 0;                 // 0x00457994
-         }
+         delete [] preferredDisplayNameText;                     // 0x00457964
... (140 more lines: git diff -W 4b365fdf6 ea3080bad -- src/game/code/ssShapeObject.cpp)
```

## 91. `StaticShape::shapeFlagsChanged` 0x00452028 (src/game/code/ssShapeObject.cpp, 541 bytes, was DIFF)

2026-12-01 22:02, merge 4b365fdf6.
- shapeFlagsChanged matches through a StaticShape::getDamageGroup inline; OPEN notes

```diff
@@ -695,146 +695,125 @@ void StaticShape::resolveCollisionImage()
 //@WRITTEN 0x00451d98 StaticShape::buildContainerBox
 void StaticShape::buildContainerBox( const TMat3F &transform, Box3F *box )
 {
    TS::ShapeInstance *shape;
    if( collisionImage.shapeInst )
       shape = collisionImage.shapeInst;
    else if( shadowRenderImage.shape )
       shape = shadowRenderImage.shape;
    else
    {
       box->fMin.set( -1.0e11f, -1.0e11f, -1.0e11f );
       box->fMax.set( -1.0e11f, -1.0e11f, -1.0e11f );
       return;
    }
 
    Box3F localBox;
    shape->getNode( 0 )->fObjectList[ 0 ]->getBox( shape, localBox );
    TMat3F composite;
    m_mul( shape->fRootDeltaTransform, transform, &composite );
    m_mul( localBox, composite, box );
 
    SimObject *terrain = manager->findObject( SimTerrainId );
    if( !terrain )
    {
       SimObject *self = this;
       const SimTime retryTime = manager->getCurrentTime() + 1.0f;
       SimMessageEvent *event = new SimMessageEvent;
       event->time = retryTime;
       event->message = 0x84;
       self->postEvent( event, false );
    }
    if( manager && SimPlanet::shadows && m_flag670 &&
        manager != SimGame::get()->getManager( SimGame::SERVER ) && terrain )
    {
       shadowRenderImage.castShadow = true;
       shadowRenderImage.lightDirection = SimPlanet::shadowDirection;
       if( !shadowRenderImage.root )
          shadowRenderImage.root = findObject( manager, SimRootContainerId, shadowRenderImage.root );
       shadowRenderImage.transform = transform;
       shadowRenderImage.shape = shape;
       Box3F shadowBox;
       if( shadowRenderImage.getShadowBox( shadowBox ) )
       {
          box->fMin.setMin( shadowBox.fMin );
          box->fMax.setMax( shadowBox.fMax );
       }
    }
    updateShadowLighting();
 }
 
-// OPEN: the original null-tests the damage parent again and reloads it (`p ? p : 0`). ssm try: static_cast,
-// dynamic_cast (a call), C casts via SimObject, and test classes with a second base before/after: Borland emits
-// no null test for any downcast, so the test is in the source; only the ternary form gets it (142/160).
-// OPEN (pass 2, opus): as above (153/160 layout-blind as it is). `( m_pDamageParent ? static_cast<ShapeGroupRep *>( m_pDamageParent ) : 0 )
-// ->refreshBoundingBox()` inside the if gets the second test and the reload (154) but tests in EAX and builds the result in EDX where the
-// original tests EDX and loads EAX; tried with NULL, `!= NULL`, the arms reversed, C casts, a named `rep` local: none closer.
-// OPEN (pass 3, fable): 141/160 (153 layout), 527 against 541 bytes.  The original: `mov edx,[p]; test edx; je END; test edx; je L;
-// mov eax,[p]; jmp M; L: xor eax,eax; M: call`: the if's load in EDX, tested twice, and both arms writing EAX with no result
-// temporary.  The byte pattern is unique in the image (the two nearest, 0x00458567 and 0x004842bd, are `p ? p->field : 0` into
-// GridFile::getLighting in matched code).  Every ternary form gives the second test and the reload but puts the if's load in EAX
-// and the result in an EDX temporary (`xor edx,edx; mov eax,edx`): 154 layout for each of `static_cast<ShapeGroupRep *>( p ? p : 0 )`,
-// `(ShapeGroupRep *) ( p ? p : NULL )`, `( p ? (ShapeGroupRep *) p : (ShapeGroupRep *) 0 )`, `( !p ? 0 : cast )`, and a member inline
-// `ShapeGroupRep *rep() { return p ? (ShapeGroupRep *) p : 0; }` (also as `if( p ) return ..; return 0;` and with `else`).  What puts
-// the load in EDX and the result in EAX is a named variable for the result: a file-static inline `f( SimShapeGroupRep *p ) { return
-// p ? static_cast<ShapeGroupRep *>( p ) : 0; }` (156 layout: `mov eax,edx; test eax,eax; jne; xor eax,eax`, no reload) and `ShapeGroupRep
-// *rep = 0; if( p ) rep = cast( p );` in the block (157: `xor eax,eax; test edx; je; mov eax,edx`); the same inline taking
-// `SimShapeGroupRep *&p` has the second test and the reload (158) through `lea eax,[ebx+0x200]` and an ECX result.  Also: `rep` by
-// if/else in the block (154, no reload), `rep = p ? cast : 0` declared in the block or at the top (151), dynamic_cast (a call),
-// a cast through SimObject (as now).  Not tried: an inline that takes the StaticShape (`this`-like) by value and reads the member twice.
-// OPEN (pass 4, opus): --flow says exactly the pass-3 finding (a second test of [+0x200] and its reload feeding refreshBoundingBox's
-// `this`); not reworked this pass.
-// OPEN (pass 5, opus): --flow as pass 4. `( m_pDamageParent ? static_cast<ShapeGroupRep *>( m_pDamageParent ) : 0 )->refreshBoundingBox();`
-// in the if: 154 layout but dist 22 -> 45 (EAX/EDX roles swapped round the whole tail); `(ShapeGroupRep *) ( p ? p : 0 )` the same output.
-// OPEN (pass 6, opus): `alloc --sub` with that ternary `--solve`: 142 as it is, best 144 ("@temp5 must not be a register
-// candidate", @temp5 = the if's load of +0x200, the original's EDX), not solved by any priority change (65 compiles): the
-// solve's lead does not translate into the ternary body either; not reworked further.
-// OPEN (pass 7, opus): bytes-first: the rest of the body is the original's; only the damage-parent block differs.  A file-static
-// inline over the shape (`damageGroup( this )->refreshBoundingBox()`, `refreshDamageGroup( this )`) does not compile: m_pDamageParent
-// is protected in SimShape, so such an inline would have to be a SimShape/StaticShape member (a header change, not tried).
+// The damage parent as the StaticShape's ShapeGroupRep, NULL-safe.  shapeFlagsChanged tests the member, then calls this: the
+// original tests the member's load again and reloads it for the result (0x004520a8..0x004520b7).
+inline ShapeGroupRep *StaticShape::getDamageGroup()
+{
+   ShapeGroupRep *group = m_pDamageParent ? static_cast<ShapeGroupRep *>( m_pDamageParent ) : 0;
+   return group;
+}
+
 //@WRITTEN 0x00452028 StaticShape::shapeFlagsChanged
 // 544 bytes, vtable +0xe0.
 void StaticShape::shapeFlagsChanged()
 {
    // A recovered resource transition is required when a previously destroyed resource is restored.
    if( manager && !testShapeFlag( SFIsDestroyed ) && m_flag67f )
    {
       unloadingResources();                                       // vtable +0xf4
       loadedResources();                                          // vtable +0xf8
       animationParamsChanged();                                    // vtable +0xfc
       m_flag67f = false;                                          // 0x00452068
       if( manager == SimGame::get()->getManager( SimGame::SERVER ) )
          clearShapeFlag( SSDamageEffectsActiveFlag );             // 0x0045208a
       m_burning67e = false;                                       // 0x00452091
    }
 
    selectShadowImageShape();          // 0x0045209a
    resolveCollisionImage();                                      // 0x004520a1
    if( m_pDamageParent )
-      static_cast<ShapeGroupRep *>( m_pDamageParent )->refreshBoundingBox();   // 0x00450d48
+      getDamageGroup()->refreshBoundingBox();   // 0x00450d48
 
    setPosition( getTransform(), true );                          // 0x004520fc copies +0x94 as the by-value parameter
 
    Parent::shapeFlagsChanged();                                  // 0x00452103 -> 0x0068714c
 
    if( manager && testShapeFlag( SFIsDestroyed ) && !m_flag67f )
    {
       type.clear( 0x30000 );                                      // 0x00452136
       char attackerId[ 8 ];
       itoa( (int) m_structureScripts.lastAttackerId, attackerId, 10 );
       runStructureScript( 3,
... (36 more lines: git diff -W 062b18fee 4b365fdf6 -- src/game/code/ssShapeObject.cpp)
```

## 92. `ESCSDelegate::onConnectionError` 0x0045febc (src/game/code/ssShippedCSDelegate.cpp, 498 bytes, was DIFF)

2026-12-01 22:02, merge 4b365fdf6.
- onConnectionError matches through a PlayerManager::getPlayerRep inline

```diff
@@ -941,86 +941,72 @@ bool ESCSDelegate::onAdd()
 // Slot 34, 0x0045fd7c.  A rejection from anywhere but the server this delegate dialled is printed and ignored.  Otherwise the shell is
 // restored, the script named by $Gui::OnErrScreen runs, the tag 0x2003b text with the reason becomes $Dlg::Error, the cursor comes back,
 // the error screen opens, the coordinator stops and the parent finishes.
 //@WRITTEN 0x0045fd7c ESCSDelegate::onConnectionRejected
 void ESCSDelegate::onConnectionRejected(DNet::VC *vc, BYTE *data, int datalen)
 {
    if( strcmp( vc->getAddressString(), mConnectAddress ) != 0 )
    {
       Console->printf( SimTagDictionary::getString( IDSTR_IGNORE_REJECT ), vc->getAddressString(), mConnectAddress );
       return;
    }
    SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
    Console->evaluate( "GoToShellRes();", false, 0, 0 );
    Console->evaluate( Console->getVariable( "Gui::OnErrScreen" ), false, 0, 0 );
    char buf[ 256 ];
    sprintf( buf, SimTagDictionary::getString( manager, IDSTR_CONNECTION_REJECTED ), data );
    Console->setVariable( "Dlg::Error", buf );
    Console->evaluate( "clientCursorOn();", true, 0, 0 );
    canvas->onMessage( 0, IDDLG_ERROR );
    ( (ActionCoordinator *) manager->findObject( ActionCoordinatorId ) )->deactivate();
    Parent::onConnectionRejected( vc, data, datalen );
 }
 
 // Slot 28, 0x0045febc (Ghidra: enterContainer).  A packet stream died of a bad packet.  The server names the offender, drops its player
 // if the roster still holds it and hangs up with the tag 0x20f83 text.  A client lets the parent tell the script, renumbers its manager,
 // frees the roster, returns to the shell, stops the coordinator, tears down a server it created, and shows the error dialog.
 //@WRITTEN 0x0045febc ESCSDelegate::onConnectionError
-// OPEN: 129 of 142.  The original loads `pstream->getId()` after the rep's id and again for the call; ours loads it once, first (the two
-// getId() calls are one common subexpression here).  The rep goes through a local, which gets the original's index copy and register
-// for the rep (+1).  With playerReps as VectorPtr the copy appears too but PlayerManager.cpp stops compiling.  ssm try: swapped comparison
-// operands, `int id = pstream->getId()` hoisted (worse), field access (private), loop variable declared outside: no change or worse.
-// Review: the canvas sequence already matches; the difference is only in the loop (`mov ecx,eax` index copy, base in edi).  Also tried: no rep
-// local, getId() == rep->id, a Vector & local, address()[ i ]: no gain.  Of the five `mov r,r; mov r,[r+0x474]` sites in the image only this one
-// is an index copy; a nested inline (VectorPtr's operator[] calls Parent::operator[]) would give it.
-// OPEN (pass 2, opus): unchanged, 137/142 layout-blind.  Also tried: a file-local inline taking the Vector & and the index, and one
-// taking the PlayerManager * and the index (each 135, worse); no rep local (136).
-// OPEN (pass 3, opus): bytes-first reading gives our body except the loop's element read: the original copies i (mov ecx,eax), reads the
-// array base into EDI, finishes rep->id before loading pstream's id, then reloads the id for the call (xchg edx,eax: the id built
-// before the reloaded playerManager).  The whole rest matches.  Points at playerReps being a VectorPtr<PlayerRep *> (a header
-// change to PlayerManager.h and its users, not made this pass).
 void ESCSDelegate::onConnectionError(Net::PacketStream *pstream, const char *string)
 {
    if(manager->isServer())
    {
       char buf[ 512 ];
       Console->printf("BAD_PACKET_RECEIVED: %d (%s)", pstream->getId(), pstream->getVC()->getAddressString());
       for(int i = 0; i < playerManager->playerReps.size(); i++)
       {
-         PlayerRep *rep = playerManager->playerReps[ i ];
-         if(rep->id == pstream->getId())
+         if(playerManager->getPlayerRep( i )->id == pstream->getId())
          {
             playerManager->onPlayerRemove(pstream->getId());
             break;
          }
       }
       sprintf(buf, SimTagDictionary::getString(IDSTR_ADN_BAD_PACKET_ERROR));
       pstream->getVC()->disconnect((BYTE *) buf, strlen(buf) + 1);
       pstream->connectionDied();
       pstream->deleteObject();
    }
    else
    {
       Parent::onConnectionError(pstream, string);
       SimGroupObjectIdEvent event1( 0 );
       manager->processEvent( &event1 );
       playerManager->destroyObjectArrayOfArrays();
       SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
       Console->evaluate( "GoToShellRes();", false, 0, 0 );
       Console->evaluate( "clientCursorOn();", true, 0, 0 );
       ( (ActionCoordinator *) manager->findObject( ActionCoordinatorId ) )->deactivate();
       if( Console->getBoolVariable( "$Gui::ServerCreated", false ) )
          Console->evaluate( "deleteServer();", false, 0, 0 );
       Console->setVariable( "$Dlg::Error", string );
       canvas->onMessage( 0, 0x186ad );
       canvas->onMessage( 0, IDDLG_ERROR );
    }
 }
 
 // ESCSDelegate::onConnectionDropped, 0x004600b0 (Ghidra names it findIntersections), 906 bytes.  The
 // first transcription here was Tribes's: scripts onConnection(TimedOut) / onConnection(Dropped),
 // which no Starsiege script defines, so a client whose server went away stayed on Play.gui while the
 // parent deleted the connection and the mission's ghosts with it -- SimContainerRenderContext::unlock
 // (0x00589ee8) then read the SimTerrain it looks up by id and found none (r69c-d4-1, +0xba, read of
 // 0x2e4; the shipped unlock has no null test either).  The shipped arm returns to the shell instead.
 //
 //@WRITTEN 0x004600b0 ESCSDelegate::onConnectionDropped
```

## 93. `Vehicle::maybePostRandomChatMessage` 0x0047afe8 (src/game/code/ssVehicleModule.cpp, 564 bytes, was DIFF)

2026-12-01 21:31, merge 062b18fee.
- maybePostRandomChatMessage matches: PlayerManager::get, draw through ssScaleRandomDraw

```diff
@@ -11527,100 +11527,86 @@ extern Random ssGameRandom;
 // How many of the three companion pilot slots are bound and active; the shipped routine expands it twice.
 static inline Int32 ssCountLiveChatterSlots()
 {
    Int32 live = 0;
    if( gCampaignRoster.pilots[ 1 ] && gCampaignRoster.pilots[ 1 ]->active ) live++;    // 0x0047b053
    if( gCampaignRoster.pilots[ 2 ] && gCampaignRoster.pilots[ 2 ]->active ) live++;    // 0x0047b065
    if( gCampaignRoster.pilots[ 3 ] && gCampaignRoster.pilots[ 3 ]->active ) live++;    // 0x0047b077
    return live;
 }
 
-// One unit-interval draw from the game stream times `scale`; the shipped routine expands it with the scale copied into
-// its own frame slot (0x0047b176..0x0047b19a).
+// One unit-interval draw from the game stream times `scale`; the shipped routine expands it twice, the second time with
+// the scale copied into its own frame slot (0x0047b176..0x0047b19a).
 static inline float ssScaleRandomDraw( float scale )
 {
    return (float) ssGameRandom.getInt() * SSCA_RAND_SCALE * scale;
 }
 
-// OPEN: 118/191 (162 layout, 576 of 564 bytes).  The original keeps weight in esi, the manager in edi and the findObject result in esi
-// (then the speaker), the cast result only in ecx (no slot), and senderOverride in its stack slot; ours puts weight in edi,
-// senderOverride in esi and spills the cast result.  Tried: PlayerManager::get( manager / getManager() ), the cast straight into
-// the loop, ( *it )->id, the manager local for the post, an iterator typedef, --probe (manager +2 only).  2026-11-24: a grid of
-// manager / holder locals (each present or folded into the cast) x rep local x manager for the post: no change.  Note the first
-// live-slot expansion keeps pilots[ 2 ] in edi in the original, so edi is free there: the cause is weight getting edi.
-// OPEN (pass 2, opus): class 3, 165/191 (185 layout, 560 of 564 bytes) after `pilotRecord` read at each use (no `pilot` local:
-// weight now in ESI as the original).  Left: the original keeps `manager` in EDI and the findObject result in ESI (both callee-saved,
-// one use each), ours both in EAX.  Tried: the three locals declared bare then assigned (no change), `players` declared bare (no
-// change), `if( ( holder = manager->findObject( .. ) ) != 0 ) players = dynamic_cast<..>( holder );` (187 layout, 580 bytes),
-// --probe (`(void) holder;` +1 only).
 //@WRITTEN 0x0047afe8 Vehicle::maybePostRandomChatMessage
 bool Vehicle::maybePostRandomChatMessage( Int32 baseIndex, Int32 weight,
                                             float probability, float loudnessScale, Int32 senderOverride )
 {
    // 0x0047afff..0x0047b021: one chain, every failing test leaves through the same `xor eax,eax`.
    if( !gCampaignRoster.saveGameLoaded                          // 0x0047aff8 -- THE DEATHMATCH EXIT
        || probability == 0.0f                                   // 0x0047b001, x87 `je`
        || !gSquawkEnabled                                       // 0x0047b00f
        || !chatterAllowed )                                   // 0x0047b019
       return false;
 
    if( pilotRecord && pilotRecord->recordId != 0 && pilotRecord->recordId < 16 )   // 0x0047b032 / 0x0047b03d / 0x0047b049, `cmp ecx,0x10 ; jge`
    {
       // The live-slot count is in line twice (0x0047b04f..0x0047b08e, again at 0x0047b0a1..0x0047b0e0).
       if( ssCountLiveChatterSlots() != 0 && probability != 1.0f )   // 0x0047b091 / 0x0047b09f
          probability = probability / (float) ssCountLiveChatterSlots();   // 0x0047b0e7, `fdivr`
 
-      float draw;
-      const float span = (float) weight / probability;         // 0x0047b0f3
-      draw = (float) ssGameRandom.getInt() * SSCA_RAND_SCALE * span;  // 0x0047b10e
+      // The span weight / probability is the inline's `scale` (its slot at [ebp-0xc]).
+      float draw = ssScaleRandomDraw( (float) weight / probability );   // 0x0047b0f3..0x0047b117
 
       if( (float) weight > draw )                              // 0x0047b126, `jbe` leaves
       {
          const Int32 index = (Int32) draw;                     // 0x0047b12f, `_ftol`
 
-         SimManager *manager = getManager();          // 0x0047b137
-         SimObject *holder = manager->findObject( PlayerManagerId );
-         PlayerManager *players = dynamic_cast<PlayerManager *>( holder );  // 0x0047b160
+         PlayerManager *players = PlayerManager::get( getManager() );
 
          // The cast result is dereferenced at 0x0047b16a without a null test in the shipped routine.
          for( PlayerRep **it = players->playerReps.begin(); it != players->playerReps.end(); it++ )
          {
             PlayerRep *rep = *it;
             Int32 speaker = rep->id;                           // 0x0047b172, rep->id
 
             const float loudness = ssScaleRandomDraw( loudnessScale );
 
             ssPostChatMessage( getManager(), speaker, senderOverride ? senderOverride : getId(),
                                0, pilotRecord->quickChat[ baseIndex + index ], loudness );   // 0x0047b19d..0x0047b1c9
 
             damageChatterTimer.reset();           // 0x0047b1d4
             chatterTimer.reset();           // 0x0047b1df
             return true;                                        // 0x0047b1e4
          }
       }
    }
 
    return false;                                                   // 0x0047b203
 }
 
 // OPEN: 69 of 128.  The original keeps the slot pointer in ebx (also `rec`, and the inline's index) and leaves `inRun` in memory
 // ([ebp-0xd], `inc BYTE PTR`); ours gives ebx to inRun.  MATCH (128 of 128) is reached by three dead uses: `(void) slot;` in the
 // `if( !inRun )` branch, `const Int32 code = rec->code;` before the null test, and `(void) rec;` after it.  Not committed (a contortion):
 // the original has one more use of slot and of rec that the compiler folds away, and I could not find the natural statement.  Also
 // tried: one `slot` variable for both uses, bool/char/Int32 inRun, slot declared first, loop shapes, all 24 orders of the first four
 // declarations, a dead `firstSlot = slot` local (same as the (void)), --probe.  2026-11-24: as a Vehicle member
 // (postLoadoutActionEvents( float )) and mountSlotAt written as if / return: both unchanged (69/110).
 // OPEN (pass 3, opus): 69/128 (110 layout).  --flow: the same blocks; its `!= 0` on a merged value at 0x0047b27a is inRun
 // read from its slot (`mov dl,[ebp-0xd]; test dl,dl`) against ours in EBX, and the findRegistryEntryByKey argument lines
 // are kuna's view of EAX: allocation, not computation.  --shapes --climb --beam 3: best 71/112 by declaring `UInt8 inRun`
 // first (the sweep's chain too); not kept, the frame (inRun at [ebp-0xd], after count) says it is declared last.
 // OPEN (pass 2, opus): 69/128 (110 layout).  `(void) &inRun;` puts inRun in its slot with `inc BYTE PTR` as the original has it, but
 // then count leaves its slot for EDI (61/100); `(void) &inRun; (void) &count;` (and `&first`) 57/100.  So the address-taken pattern
 // is not it here: the original keeps count in a slot too, which the dead-use MATCH above explains better.
 // OPEN (pass 4, opus): 69/128 (110), unchanged; written again from the bytes, the body is this one (--flow: the same blocks).
 // The table (alloc): inRun 8.01 ranks just above slot 8, so inRun takes EBX (the only callee-saved byte register) and slot
 // EAX; the original ranks slot first, slot takes EBX and inRun, with no byte register left, stays in [ebp-0xd] (the 10 bytes
 // the original is longer are those memory accesses).  --solve (140 compiles): not solved by priorities, best 82/128 with rec
 // not a candidate.  Tried: `++inRun`, `inRun += 1`, `inRun == 0`, the else arm as `continue;` + `if( inRun ) break;` or
 // as a braced block (all the same code); no slot local (67/108); `Int32 code = vehicle->mountSlotAt( first + sample )->code;`
 // for rec (73/114 but 362 bytes, away from 374: not kept).
 //@WRITTEN 0x0047b21c ssPostLoadoutActionEvents
```

## 94. `SimGui::HudMtrRadar::drawLinearGaugeBar` 0x00518cc0 (src/engine/SimGui/code/ssHudMtrRadar.cpp, 476 bytes, was DIFF)

2026-12-01 21:31, merge 062b18fee.
- drawLinearGaugeBar matches: y sums written table + offset.y, no local

```diff
@@ -1201,38 +1201,28 @@ void HudMtrRadar::renderPercentBar( GFXSurface *surface, Point2I offset, float v
 //---------------------------------------------------------------------------------------------
 // 0x00518cc0, 476 B.  The linear gauge: `value` (-1 .. 1) mapped onto the needle's travel picks one of the 30 needle
 // corner triangles, drawn in palette entry 0xf8.
 //@WRITTEN 0x00518cc0 SimGui::HudMtrRadar::drawLinearGaugeBar
 void HudMtrRadar::drawLinearGaugeBar( GFXSurface *surface, Point2I offset, float value )
 {
    Point2F corner1, corner2, corner3;   // never read; see renderPercentBar
    float travel = ( gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.c4 - gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.c3 ) * ( value + 1.0f ) * 0.5f;   // 0x00518ce7
    float step = ( gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.c4 - gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.c3 ) * HUD_RADAR_LINEAR_STEP;   // 0x00518d28..0x00518d51
    Int32 index = (Int32) ( travel / step );                    // 0x00518d54
    if( index >= HUD_RADAR_NEEDLE_COUNT )                       // 0x00518d61
       index = 0;
    surface->setFillColor( HUD_RADAR_SWEEP_COLOR );             // 0x00518d68
    Point3F v1, v2, v3;
-   // OPEN: 138/147.  The original loads offset.y into edx after x1 (we load it before the index lea), so the index
-   // takes ecx/edi.  Tried: the local's position, const, a reference, casts on offset.y, the dead initialisers' values.
-   // Review: unlike the three rotated gauges (fild [ebp+0x10] each time) the original holds offset.y as an int in edx, so some
-   // int-typed name for it is real; without the local (plain offset.y, per set() call or all three) 132 or worse; declared without
-   // initialiser and assigned just before v1.set: no change.
-   // OPEN (pass 2, opus): unchanged (139/147).  Also tried: `Int32 y` declared after the dead corners (no change) and at the top with
-   // the set() calls on it (115), an `Int32 x = offset.x` beside it (109).
-   // OPEN (pass 3, opus): class 3, 139/147.  Locator: `Int32 y;` and `( y = offset.y ) + ..p0.y` inside the first set() call
-   // MATCHES (147/147), so y is a register variable first loaded after v1's x is computed; that form is a contortion and is not
-   // committed.  Also tried: `float y = offset.y` (114), `Point2I pos = offset; Int32 &y = pos.y;` (133), an `Int32 x` local
-   // (no change), operand order `table + offset.x` (no change).  Next: a source form that defines y inside the first statement.
-   Int32 y = offset.y;
-   v1.set( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.corners[ index ].p0.x, y + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.corners[ index ].p0.y, 1.0f );
-   v2.set( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.corners[ index ].p1.x, y + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.corners[ index ].p1.y, 1.0f );
-   v3.set( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.corners[ index ].p2.x, y + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.corners[ index ].p2.y, 1.0f );
+   // The y sums are written table + offset.y: the int on the right goes through edx (loaded once) to fild, where
+   // offset.x on the left is fild'ed from the parameter each time.
+   v1.set( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.corners[ index ].p0.x, gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.corners[ index ].p0.y + offset.y, 1.0f );
+   v2.set( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.corners[ index ].p1.x, gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.corners[ index ].p1.y + offset.y, 1.0f );
+   v3.set( offset.x + gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.corners[ index ].p2.x, gHudRadarGeometry[ m_canvasMeetsMinimumResolution ].needle.corners[ index ].p2.y + offset.y, 1.0f );
    surface->addVertex( &v1, (DWORD) 0 );                       // 0x00518e54
    surface->addVertex( &v2, (DWORD) 0 );                       // 0x00518e62
    surface->addVertex( &v3, (DWORD) 0 );                       // 0x00518e70
    surface->emitPoly();                                        // 0x00518e79
 }
 
 //---------------------------------------------------------------------------------------------
 // 0x00518e9c, 396 B.  The pip: the angle (radians) as degrees wrapped into one turn, the 3-degree cell it falls in (cell 0 past 0x77), and that cell's pip triangle filled in palette entry `color`.
 //@WRITTEN 0x00518e9c SimGui::HudMtrRadar::drawRotatedHudGauge2
```

## 95. `SimGui::HudMtrIntDamage::onAdd` 0x00525ee4 (src/engine/SimGui/code/ssHudMtrIntDamage.cpp, 460 bytes, was DIFF)

2026-12-01 21:31, merge 062b18fee.
- HudMtrIntDamage::onAdd matches via an inline taking (codes, damage); OPEN notes

```diff
@@ -43,64 +43,66 @@ namespace SimGui
 //---------------------------------------------------------------------------------------------
 // 0x00525df0, 242 B.  HudMtrCtrl() (0x00515abc), the two vtables, Slot[2] at +0x298 (vector_new_ldtc_, element
 // constructor 0x00526888), Vector<int>( 5 ) at +0x2c4, then the body: the option vector is emptied and
 // refilled with 8, 7; +0x2c0; the two slots (tag, f0C, pos).
 //@WRITTEN 0x00525df0 SimGui::HudMtrIntDamage::HudMtrIntDamage
 HudMtrIntDamage::HudMtrIntDamage()
 {
    m_options.clear();                       // 0x00525e41
    m_options.push_back( (OptionType) 8 );  // 0x00525e47..0x00525e65
    m_options.push_back( (OptionType) 7 );  // 0x00525e69..0x00525e8b
    m_textContainer = 0;                        // 0x00525e8f
    m_slots298[ 0 ].tag = IDFNT_HUD_LOW_RES_DIM;              // 0x00525e9b
    m_slots298[ 0 ].f0C = 0;                    // 0x00525ea9
    m_slots298[ 0 ].pos.set( 0xa0, 0 );         // 0x00525eaf / 0x00525eb5
    m_slots298[ 1 ].tag = IDFNT_HUD_HIGH_RES_DIM;              // 0x00525ebe
    m_slots298[ 1 ].f0C = 0;                    // 0x00525ecc
    m_slots298[ 1 ].pos.set( 0xd2, 0 );         // 0x00525ed2 / 0x00525ed8
 }
 
 //---------------------------------------------------------------------------------------------
 // 0x00525ee4.  Add the base, make the container with the title line (the pooled text child, centred, sized to
 // its text), collect the damage codes to watch (all above 0x3f, less 0x43 and 0x40), and ask for a refresh.
-// OPEN: 135 of 148; the shipped call of 0x0046388c builds &m_bindingCodes first and swaps it into place (mov ecx,edx / mov edx,eax / mov eax,ecx), and the callee itself (Damage::collectCodesAbove0x3f) keeps `this` in EBP and the code in EDI, ours the reverse.  Tried: member with pointer and with reference, free function, `Int32 code` declared outside, while loop, `>= 0x40`.
-// OPEN (pass 2, opus): `Vector<int> &codes = m_bindingCodes;` declared just before the call and passed to it (the loop still on
-// the member) gives MATCH 148/148; not applied, a reference used once only to reorder the arguments (the brief forbids it), and
-// the same reference used in the loop too drops to 92.  Points at an inline wrapper the original calls with (codes, damage);
-// none found in the headers.  Tried: `Damage &damage = ...;`, `Damage *damage = &...;`, a cast to Damage &: no change.
+// The call of 0x0046388c goes through an inline taking the list first: the shipped code builds &m_bindingCodes before the
+// damage record and swaps the two into place (mov ecx,edx / mov edx,eax / mov eax,ecx); a direct member call does not.
+static inline void collectDamageCodes( Vector<int> &codes, Damage &damage )
+{
+   damage.collectCodesAbove0x3f( codes );
+}
+
 //@WRITTEN 0x00525ee4 SimGui::HudMtrIntDamage::onAdd
 bool HudMtrIntDamage::onAdd()
 {
    if( !Parent::onAdd() )                                                  // 0x00525eee
       return false;
 
    m_textContainer = new Control;                                          // 0x00525efe..0x00525f1c  new 0x1ac
    manager->addObject( m_textContainer );                                  // 0x00525f29  slot +0x5c
    addObject( m_textContainer );                                           // 0x00525f36  slot +0x5c
    m_textContainer->setStable( true );                                     // 0x00525f3f
    setCanvasMeetsMinimumResolution( m_canvasMeetsMinimumResolution );      // 0x00525f43..0x00525f4d  slot +0x10c
    setPositionFraction( m_positionFraction );                              // 0x00525f53..0x00525f6c  slot +0x104
 
    SimObjectList::iterator cursor = m_textContainer->begin();              // 0x00525f72..0x00525f7f
    TextWrap *title = acquirePooledTextWrap( cursor, 0 );                   // 0x00525f84
    title->setText( SimTagDictionary::getString( IDSTR_ADN_INT_STATUS ) );  // 0x00525f8b..0x00525f99
    title->alignment = TextWrap::CenterJustify;                             // 0x00525f9e
    title->extent.y = title->getMinYExtent();                               // 0x00525fa8..0x00526013
    m_textContainer->extent.y += HUD_INTDMG_TEXT_SPACING;                   // 0x0052601f
 
-   m_watchedVehicle->esDamageRecord.collectCodesAbove0x3f( m_bindingCodes );   // 0x00526026..0x0052603e
+   collectDamageCodes( m_bindingCodes, m_watchedVehicle->esDamageRecord );   // 0x00526026..0x0052603e
    m_dirty2D4 = true;                                                      // 0x00526043
 
    for( Int32 i = 0; i < m_bindingCodes.size(); i++ )                      // 0x0052604a
    {
       if( m_bindingCodes[ i ] == 0x43 || m_bindingCodes[ i ] == 0x40 )     // 0x0052604e..0x00526062
       {
          m_bindingCodes.erase( i );                                        // 0x00526067..0x0052609a
          i--;                                                              // 0x0052609c
       }
    }
    return true;                                                            // 0x005260a8
 }
 
 //---------------------------------------------------------------------------------------------
 // 0x005260b0, 8 B, slot 14.  HudMtrCtrl::onRemove and nothing else.
 //@WRITTEN 0x005260b0 SimGui::HudMtrIntDamage::onRemove
```

## 96. `SimGui::HudMtrCommand::setOrderTarget` 0x0052a060 (src/game/code/ssHudMtrCommand.cpp, 731 bytes, was DIFF)

2026-12-01 21:31, merge 062b18fee.
- setOrderTarget matches through a Vehicle::getTrackedTarget inline; OPEN notes

```diff
@@ -388,87 +393,81 @@ void HudMtrCommand::buildDefaultActionMap()
 //@WRITTEN 0x0052a02c SimGui::HudMtrCommand::selectGlobalNameList
 Int32 HudMtrCommand::selectGlobalNameList(unsigned char general)
 {
    Vector<SSOrderEntry> &list = commandOrderList(general);
    Int32 pages = list.size() / HUD_COMMAND_ITEMS_PER_PAGE;
    if (list.size() % HUD_COMMAND_ITEMS_PER_PAGE) ++pages;
    return pages;
 }
 
-// OPEN: the original keeps tracked in esi for the dynamic_cast (test esi / mov edx,[esi] / push esi); `(void) tracked;` after the cast gets esi and 202 of 205 but the vtable load still goes through eax where the original uses edx; tried: (void) target, tracked inlined, --probe; round 77: a targetIndex local, `!= NULL`, no Int32 cast, `SimObject *const`, a Vehicle local: no change.
-// OPEN (pass 1, opus): class 3, 201/205.  The original loads the tracked target into ESI (`mov esi,[eax+0x604]`, the load
-// scheduled before `add esp`) and runs the dynamic_cast on ESI; ours keeps `tracked` in EAX.  The same picture as
-// Vehicle::maybePostRandomChatMessage (findObject result in ESI).  Tried: no local (the member is re-read inside the cast
-// expansion, 199), `(SimObject *)` cast on the member (199), a `Vehicle *vehicle` local (198), tracked/target declared bare
-// (no change), if/else and `if( ( target = .. ) != 0 )` for the ternary (199-200), `tracked` reused for the root's findObject
-// (189), --probe (`(void) tracked;` +1).
+// The tracked target comes through the vehicle's inline getter: the dynamic_cast's operand is the inline's result, held in
+// ESI (a named local or the member read in place puts it in EAX).
 //@WRITTEN 0x0052a060 SimGui::HudMtrCommand::setOrderTarget
 void HudMtrCommand::setOrderTarget(const SSOrderEntry &entry)
 {
-   SimObject *tracked = m_watchedVehicle->trackedTarget;
-   SimNetObject *target = dynamic_cast<SimNetObject *>(tracked);
+   SimNetObject *target = dynamic_cast<SimNetObject *>(m_watchedVehicle->getTrackedTarget());
    Console->setIntVariable("$Order::Target", target ? Int32(target->getNetIndex()) : -1);
    SimContainer *root = dynamic_cast<SimContainer *>(manager->findObject(SimRootContainerId));
    SimContainerQuery query;
    query.id = m_watchedVehicle->getId();
    query.type = UInt32(-1);
    query.mask = HUD_COMMAND_TARGET_MASK;
    TMat3F transform;
    m_watchedVehicle->computeAimedMountWorldTransform(&transform);
    query.box.fMin = transform.p;
    Point3F reach(0.0f, HUD_COMMAND_RAY_LENGTH, 0.0f);
    m_mul(reach, transform, &query.box.fMax);
    SimCollisionInfo collision;
    Point3F point;
    if (root->findLOS(query, &collision, SimCollisionImageQuery::Normal)) {
       m_mul(collision.surfaces[0].position, collision.surfaces.tWorld, &point);
    } else {
       Point3F fallback(0.0f, Console->getFloatVariable("$Order::LosDefaultLen", HUD_COMMAND_DEFAULT_RAY_LENGTH), 0.0f);
       m_mul(fallback, transform, &point);
    }
    Console->setFloatVariable("$Order::PosX", point.x);
    Console->setFloatVariable("$Order::PosY", point.y);
    ESNavMarker *marker = ssRefreshOrderTargetEntry(m_watchedVehicle);
    if (marker) {
       Console->setBoolVariable("$Order::NavPosSet", true);
       Point3F navPosition = marker->getTransform().p;
       Console->setFloatVariable("$Order::NavPosX", navPosition.x);
       Console->setFloatVariable("$Order::NavPosY", navPosition.y);
    } else {
       Console->setBoolVariable("$Order::NavPosSet", false);
    }
    Console->evaluate("focusServer();", true, 0, 0);
    if (gSSOrderMenuGeneral) {
       Console->evaluate(entry.execStr, true, 0, 0);
    } else {
       for (Int32 i = 0; i < 3; ++i) {
          if (gSSOrderMenuSquad[i]) {
             Console->evaluatef("$Order::Recipient = \"PlayerSquad\\\\squadmate%d\";", i + 1);
             Console->evaluate(entry.execStr, true, 0, 0);
          }
       }
    }
    Console->evaluate("focusClient();", true, 0, 0);
 }
 
 }
 
 //---------------------------------------------------------------------------------------------
 // setNameInList -- 0x0052a33c.
 //
 //     removeNameFromList(label, flag);                  ; the SAME flag, so a re-add replaces
 //     n = stringTable.insert(label,   false);
 //     v = stringTable.insert(execStr, false);
 //     list[0]++;                                        ; increment, then grow if needed
 //     if (list[0] > list[4]) resize(list, list[0]);      ; 0x00403308
 //     list[0xc][(list[0]-1)*8 + 0] = n;
 //     list[0xc][(list[0]-1)*8 + 4] = v;
 //     *(char *) 0x006f387c = 1;
 //
 // It does NOT reset 0x006f3878 -- only a removal does.  That asymmetry is in the shipped code and
 // is reproduced: adding an entry leaves the menu index alone, removing one invalidates it.
 //
 // The remove-then-append means a repeated label MOVES TO THE END rather than updating in place.
 // The mission scripts lean on this: squadActions.cs re-adds labels it has just removed, and the
 // resulting order is what the menu shows.
 //
 //@ 0x0052a33c
```

## 97. `DustManager::updateAndReapEntries` 0x0045d648 (src/game/code/ssDustPool.cpp, 262 bytes, was DIFF)

2026-12-01 20:59, merge 8b03d19c4.
- updateAndReapEntries matches: blocks[ i ] indexed; OPEN notes on four others

```diff
@@ -218,119 +218,109 @@ bool DustManager::collectNearbyFxImages( SimRenderQueryImage *query )
 //--------------------------------------------------------------------------------------------
 // updatePooledEffectNode (0x0045d584, 175 bytes, 57 instructions) -- the sweep's predicate.
 //
 // `this` IS IN EAX AND IS NEVER READ.  The prologue is `mov ebx,edx`, and every memory reference
 // in the body is off EBX -- the entry -- or off [ebp+8], the frame delta.  It is a member only by
 // its mangled name, `@DustManager@updatePooledEffectNode$qqrp9PoolEntryf`: __fastcall, this in
 // EAX, the PoolEntry* in EDX, the float on the stack, `ret 4`.
 //
 // THE ONE `false` EXIT IS EXPIRY, which is what lets updateAndReapEntries above read a false
 // return as "reap this entry".  Three things happen on the way there and they are in this order:
 //
 //   0x45d58d   delay > 0      -> delay -= dt, return true.  The lifetime is NOT touched while the
 //                               delay is running, which is what makes the two fields a delay and a
 //                               lifetime rather than two timers.
 //   0x45d59e   lifetime -= dt; <= 0 -> return false.
 //   0x45d5b8   if still animating, advance the emitter and CLEAR the flag if its time did not
 //              increase.  The old time is saved to a stack slot BEFORE the call and compared with
 //              `ja` after it, so the flag survives only a STRICT increase.
 //   0x45d5e0   lifetime < 0.4 -> arm the target's fade.
 //
 // THE 0.4 THRESHOLD AND THE MULTIPLIER ARE THE SAME NUMBER.  0x45d638 is 0.4f (cd cc cc 3e) and
 // 0x45d63c is an 80-bit constant that is 1/0.4f to the bit -- so the shipped `fld TBYTE / fmul` is
 // Borland folding a DIVIDE BY 0.4f into a reciprocal multiply at extended precision, not a
 // separate magic number.  Written as the divide it came from; the generated code is checked
 // against the shipped bytes rather than assumed.
 //--------------------------------------------------------------------------------------------
 //@WRITTEN 0x0045d584 DustManager::updatePooledEffectNode
 bool DustManager::updatePooledEffectNode(PoolEntry* in_pEntry, float in_dt)
 {
    if (in_pEntry->delay <= 0.0f) {
       if ((in_pEntry->lifetime -= in_dt) > 0.0f) {
          if (in_pEntry->animating) {
             float before = in_pEntry->image.thread->getPosition();
 
             in_pEntry->image.thread->AdvanceTime(in_dt);
             if (in_pEntry->image.thread->getPosition() <= before)
                in_pEntry->animating = false;
          }
 
          if (in_pEntry->lifetime < DUST_FADE_TIME)
             in_pEntry->image.shape->setAlphaAlways(true, in_pEntry->lifetime / DUST_FADE_TIME);
 
          return true;
       } else
          return false;
    } else {
       in_pEntry->delay -= in_dt;
       return true;
    }
 }
 
 //@WRITTEN 0x0045d648 DustManager::updateAndReapEntries
-// OPEN (pass 2, Opus): 78/79 unchanged; tried (grid, each with matching tails): `for (int i = 0; i < 15; i++, ppB++)`, `for (...; i++)` with `ppB++` in the body, `while (i < 15)`, ppB declared before i: none better.
-// OPEN: 78/79 (layout 78). Prologue order only: original stores the event parameter ([esp]) before `xor eax,eax` (i = 0); ours after. ssm try: i/ppB declaration and assignment orders, --probe: no gain.
-// OPEN (pass 3, opus): not changed.  `ssm live --against`: no register differs (pEntry EBX, pBlock ESI, pNext EDI, this EBP,
-// event/i/ppB in slots in both); the difference is the order of the entry spill of `event` and `xor eax,eax`, which the
-// allocator does not decide.
 bool DustManager::updateAndReapEntries(const SimTimerEvent* event)
 {
-   int         i   = 0;
-   PoolBlock** ppB = &blocks[0];
-
-   do {
-      PoolBlock* pBlock = *ppB;
+   for (int i = 0; i < 15; i++) {
+      PoolBlock* pBlock = blocks[i];
 
       if (pBlock != 0) {
          PoolEntry* pEntry = pBlock->headLive;
 
          while (pEntry != 0) {
             PoolEntry* pNext = pEntry->next;
 
             if (updatePooledEffectNode(pEntry, event->timerInterval) == false) {
                // Unlink from the live list.
                if (pEntry->prev != 0) {
                   if (pEntry == pBlock->tailLive)
                      pBlock->tailLive = pBlock->tailLive->prev;
 
                   pEntry->prev->next = pEntry->next;
                } else {
                   if (pEntry == pBlock->tailLive)
                      pBlock->tailLive = 0;
 
                   pBlock->headLive = pEntry->next;
                }
 
                if (pEntry->next != 0)
                   pEntry->next->prev = pEntry->prev;
 
                //-----------------------------------------------------------------------------
                // Append to the reaped list. Two details are reproduced rather than tidied,
                // because the instruction stream has them: the tail advances via `tailReaped =
                // tailReaped->next` instead of `= pEntry`, and `prev` is then read back OUT of
                // tailReaped -- which by that point is pEntry, so prev points at the entry
                // itself.
                //-----------------------------------------------------------------------------
                if (pBlock->tailReaped != 0) {
                   pBlock->tailReaped->next = pEntry;
                   pBlock->tailReaped       = pBlock->tailReaped->next;
                } else {
                   pBlock->tailReaped = pEntry;
                   pBlock->headReaped = pEntry;
                }
 
                pEntry->next = 0;
                pEntry->prev = pBlock->tailReaped;
             }
 
             pEntry = pNext;
          }
       }
 
-      i++;
-      ppB++;
-   } while (i < 15);
+   }
 
    return true;
... (3 more lines: git diff -W 655406b93 8b03d19c4 -- src/game/code/ssDustPool.cpp)
```

## 98. `WeaponArray::inspectRead` 0x004980a4 (src/game/code/ssWeaponArray.cpp, 250 bytes, was DIFF)

2026-12-01 20:59, merge 8b03d19c4.
- inspectRead matches: list.bytes[ i + 1 ] indexed, not a hand-walked pointer

```diff
@@ -1725,50 +1731,40 @@ static Int32 ssSNSelectEarliestReadyWeapon( WeaponArray *weaponArray, bool allow
 //---------------------------------------------------------------------------------------------
 // THE MISSION-EDITOR INSPECTOR PAIR.  One Inspect list per slot, tag 0x3f805 + slot, whose entries
 // are { 0x1fc21, -1 } then the tag pair of every weapon type the slot's hard point admits (its
 // position code 4, or a non-empty +0xac string on the type; and the hard point's size class +0x04
 // at least the type's +0xa4), the mounted type's tag appended when not among them.  The list
 // lengths written are kept per slot in ds:0x00738438 so the read can skip the entries.  The type
 // table is ds:0x00738864 (count +0x0, record pointers +0xc), which findGlobalTypeById scans; this
 // tree keeps it as ssWeaponDefs.cpp's records, reached by index through ssWeaponTypeRecordAt.
 //---------------------------------------------------------------------------------------------
 static Int32 sWaInspectListLen[ 12 ];                          // ds:0x00738438
 
 // 0x004980a4, 250 B: each slot's selected tag read back (the list's own entries skipped), mapped
 // to the id (+0x00) of the type whose +0x9c or +0xa0 tag it is (0 if none), and the resulting
 // count + ids applied as a loadout (0x00496e18).
-// OPEN: the original copies id into a stack slot (mov ecx,esi; mov [esp],ecx) and increments t, then i, then the strength-reduced pointer (add [esp],4); ours puts the add first (70 of 84); tried: id++/i++ orders, const dst, index forms of list.bytes (all worse).
-// OPEN (pass 2, opus): 70/84 (79 layout).  The original's dst lives in a slot, stored once through ECX (`mov ecx,esi; mov [esp+0x14],
-// ecx`) after `mov edx,types; mov [esi],0; xor eax,eax`, although ESI (id) is free in the inner loop.  Tried, no change: `(void) &dst;`
-// and `(void) &id;` (locators), `(void) &t;` (worse), dst/t declared bare at the function or loop-body top and assigned later, the
-// four setup lines permuted (best 71/80), the inner test as `!= && != continue`, a while loop, a `rec` local, `i < mounts.size()`,
-// i/id assigned before the for; --probe (no hit).  A static inline lookup with the loop is not expanded (Borland: no loops inline).
 //@WRITTEN 0x004980a4 WeaponArray::inspectRead
 void WeaponArray::inspectRead( Inspect *insp )
 {
    SSMountTypeList list;
    list.bytes[ 0 ] = (UInt8) mounts.size();                    // 0x004980b4 / 0x004980b7
-   Int32  i;
-   UInt8 *id;
    Int32 tag;
-   for( i = 0, id = &list.bytes[ 1 ]; mounts.size() > i; i++, id++ )   // 0x004980bb, 0x004980c1, 0x00498179..0x00498185
+   for( Int32 i = 0; i < mounts.size(); i++ )
    {
-      insp->read( 0x3f805 + i, tag, sWaInspectListLen[ i ], (Inspect::SimTagValPair *) 0 );   // 0x004980d2..0x00498117
-      VectorPtr<SSWeaponTypeDefinition*> *types = &gSsWeaponTypes;   // 0x0049811a mov edx,0x738864: the table held in a register
-      *id = 0;                                                 // 0x0049811f
-      Int32 t = 0;                                             // 0x00498122
-      UInt8 *dst = id;                                         // 0x00498124..0x00498126
-      for( ; t < types->size(); t++ )                          // 0x00498169..0x0049816d
+      insp->read( 0x3f805 + i, tag, sWaInspectListLen[ i ], (Inspect::SimTagValPair *) 0 );
+      VectorPtr<SSWeaponTypeDefinition*> *types = &gSsWeaponTypes;
+      list.bytes[ i + 1 ] = 0;
+      for( Int32 t = 0; t < types->size(); t++ )
       {
-         if( tag == (*types)[ t ]->shortNameTag || tag == (*types)[ t ]->longNameTag )   // 0x0049813e / 0x00498153
+         if( tag == (*types)[ t ]->shortNameTag || tag == (*types)[ t ]->longNameTag )
          {
-            *dst = (UInt8) (*types)[ t ]->weaponId;                // 0x00498160..0x00498164
+            list.bytes[ i + 1 ] = (UInt8) (*types)[ t ]->weaponId;
             break;
          }
       }
    }
    applyWeaponLoadout( list.bytes );        // 0x00498192
 }
 
 
 // 0x004981a0, 450 B: one list per slot, written through Inspect::write( tag, value, n, pairs ).
 //@WRITTEN 0x004981a0 WeaponArray::inspectWrite
```

## 99. `ESShapeInstance::findPreviewAnimationCelKey` 0x004beb0c (src/game/code/ssShapeHolder.cpp, 195 bytes, was DIFF)

2026-12-01 20:59, merge 8b03d19c4.
- findPreviewAnimationCelKey matches as an ESShapeInstance member reading the node list

```diff
@@ -402,55 +402,37 @@ void ESShapeInstance::selectSkinMaterialsRecursive()
 // the module's string pool has "%s%s", "Shape File: %s", "Hierarchy:", "Sequences:" and "(none)".)
 //---------------------------------------------------------------------------------------------
 
-namespace SimGui
-{
-// OPEN: 63 of 75 (71 by layout).  The original forms the node address with `shl eax,2; add edx,eax; mov edi,[edx]` where getNode's inline gives
-// `mov edi,[edx+eax*4]`, and copies nodeIndex before spilling ecx.  ssm try: reading fNodeInstanceList directly (private), getDetail, a const
-// ShapeInstance, `size()` for empty(), `.first()`, a split declaration: no change or worse.
-// OPEN (pass 2, fable): not worked, read only.  `shl eax,2; add edx,eax; mov edi,[edx]` is the element's ADDRESS formed and then read
-// (a reference or `*( begin() + i )`), which getNode's `return fNodeInstanceList[ i ];` never gives; the function sits among
-// ESShapeInstance's members and takes the instance first, so the untested form is a member (of ESShapeInstance, or whatever class
-// the callers' instances are) reading the node list itself.  Six call sites in ssVehicleRenderImage.cpp, ssVehicleView.cpp and
-// ssVehCustController.cpp declare it by hand and would change with it.
-// OPEN (pass 3, opus): 63/75 (71 layout); the head is the only difference.  The matched getNode at 0x00469ece folds to
-// `[eax+ecx*4]`, so the original's node read is not getNode.  Tried alone, no change: `( (const TS::ShapeInstance *) shape
-// )->getNode( .. )`, nodeIndex as int/UInt32, `getNode( (int) nodeIndex )`, `getNode( nodeIndex + 0 )`; a const local is
-// worse.  The list itself is private (`*( begin() + i )`, `&list[ i ]` do not compile here): the member form is still untested.
-// OPEN (pass 4, opus): 63/75 (71 layout), unchanged.  Chain g's `if( ( subSequence = ..findSubSequence( .. ) ) == 0 )` scores
-// 69 exact only because it adds 4 bytes (`mov edi,eax` .. `mov eax,edi`, which the original lacks) and the branch targets
-// then line up: refused.  fNodeInstanceList is protected (not private), so a member of a TS::ShapeInstance subclass could
-// read it: still untested (six call sites).  --shapes --climb: nothing else.
+// A member: the node list is read directly (`fNodeInstanceList[ nodeIndex ]`, the address formed and then read), not
+// through getNode, which only a member of a ShapeInstance subclass can do.
 //@WRITTEN 0x004beb0c findPreviewAnimationCelKey
-void findPreviewAnimationCelKey( TS::ShapeInstance *shape, Int32 nodeIndex,
-                                 Int32 sequenceIndex, RealF position )
+void ESShapeInstance::findPreviewAnimationCelKey( Int32 nodeIndex, Int32 sequenceIndex, RealF position )
 {
-   TS::ShapeInstance::NodeInstance *node = shape->getNode( nodeIndex );
+   TS::ShapeInstance::NodeInstance *node = fNodeInstanceList[ nodeIndex ];
    if( node->fObjectList.empty() )
       return;
 
    TS::ShapeInstance::ShapeObjectInstance *object =
       dynamic_cast<TS::ShapeInstance::ShapeObjectInstance *>( node->fObjectList[ 0 ] );
    if( !object )
       return;
 
    TS::Shape::SubSequence const *subSequence =
-      object->fObject.findSubSequence( shape->getShape(), sequenceIndex );
+      object->fObject.findSubSequence( getShape(), sequenceIndex );
    if( !subSequence )
       return;
 
    TS::Shape::Keyframe const *key =
-      &subSequence->findCelKey( shape->getShape(), position );
+      &subSequence->findCelKey( getShape(), position );
    object->fFrameIndex = 0;
    object->fMatIndex = 0;
    object->fVisible = true;
    if( key->usesFrameTrack() )
       object->fFrameIndex = key->getIndex();
    if( key->usesVisibilityTrack() )
       object->fVisible = key->getVisibility() != 0;
    if( key->usesMaterialTrack() )
       object->fMatIndex = key->getMatIndex();
 }
-}
 
 // 0x004bebd0: the node, then its first child one level in, then its next sibling at this level.
 //@ 0x004bebd0
```

## 100. `ssAddVehicleQuotaAtTier` 0x004f0c48 (src/game/code/ssVehCustController.cpp, 177 bytes, was DIFF)

2026-12-01 20:59, merge 8b03d19c4.
- ssAddVehicleQuotaAtTier matches: indexed loops, continue tests, a counter each

```diff
@@ -231,61 +229,45 @@ void GuiVehCustController::onWake()
 //@WRITTEN 0x004f0c2c isCampaignProfileActive
 bool isCampaignProfileActive()
 {
    if( gCampaignRoster.saveGameLoaded && gCampaignRoster.campaign->usePlanetInv )
       return true;
    return false;
 }
 
 
 }  // namespace SimGui
 
 // 0x004f0c48, 180 B (Ghidra countAvailableItemsAtOrBelowTier).  Adds the source record's counts to the depot's availability counts: a component only
 // when its registry entry's tier is within `tier`, a weapon only when its type's tech level is, every chassis count that is positive.
-// OPEN: 65 of 69.  Loops 1 and 2: the original loads `source` into eax before `xor esi,esi` and forms the walking pointer with `lea edi,[eax+N]`;
-// ours loads it into edi and adds.  ssm try: every order of the three initialisers (in the for, as separate statements, from declared at the top),
-// `&source->m_x[ 0 ]`, --probe (no hit).  Loop 3 matched once its initialisers read `chassis = 0, chassisFrom, chassisTo`.
-// OPEN (pass 2, opus): index form (`count = source->m_componentQuota[ i ]; ... g_ssDepotAvailabilityRecord.m_componentQuota[ i ] += count;`)
-// gives the original's `lea edi,[eax+0x410]` (strength-reduced): loop 1 alone in that form 66/69 (only the `mov eax,[esp]` before `xor esi,esi`
-// differs), loop 3 in that form costs nothing, but loop 2 in that form (alone or with 1 and 3) drops to 55 and 36: `tier` then wins ebp from the
-// `to` temp, which the original spills.  tried with all three in index form: declaration orders of i/count, `tier >= x` compares, --probe.
-// OPEN (pass 3, opus): 65/69; the four left are `mov eax,[esp]` (source) before `xor esi,esi` and `lea edi,[eax+N]` in loops 1 and 2.  Tried:
-// all three loops in index form with block-local `Int32 count` (24), that plus `if( definition ) if( .. <= tier )` / the same for
-// component (40), and on this body: the nested ifs and `if( count <= 0 ) continue;` (65, no change).
 //@WRITTEN 0x004f0c48 ssAddVehicleQuotaAtTier
 static void ssAddVehicleQuotaAtTier( const SaveGame::Inventory *source, Int32 tier )
 {
-   Int32 i;
    Int32 count;
-   Int32 *to;
-   const Int32 *from;
-   for( i = 0, to = g_ssDepotAvailabilityRecord.m_componentQuota, from = source->m_componentQuota; i < 0x400; i++, to++, from++ )
+   for( Int32 i = 0; i < 0x400; i++ )
    {
-      count = *from;
-      if( count > 0 )
-      {
-         SSComponent *component = findRegistryEntryByKey( i );
-         if( component && component->maxAgg <= tier )
-            *to += count;
-      }
+      count = source->m_componentQuota[ i ];
+      if( count <= 0 )
+         continue;
+      SSComponent *component = findRegistryEntryByKey( i );
+      if( !component || component->maxAgg > tier )
+         continue;
+      g_ssDepotAvailabilityRecord.m_componentQuota[ i ] += count;
    }
-   for( i = 0, to = g_ssDepotAvailabilityRecord.m_weaponQuota, from = source->m_weaponQuota; i < 0x100; i++, to++, from++ )
+   for( Int32 i = 0; i < 0x100; i++ )
    {
-      count = *from;
-      if( count > 0 )
-      {
-         SSWeaponTypeDefinition *definition = ssTickFindGlobalTypeById( i );
-         if( definition && definition->techLevel <= tier )
-            *to += count;
-      }
+      count = source->m_weaponQuota[ i ];
+      if( count <= 0 )
+         continue;
+      SSWeaponTypeDefinition *definition = ssTickFindGlobalTypeById( i );
+      if( !definition || definition->techLevel > tier )
+         continue;
+      g_ssDepotAvailabilityRecord.m_weaponQuota[ i ] += count;
    }
-   Int32 chassis;
-   Int32 *chassisTo;
-   const Int32 *chassisFrom;
-   for( chassis = 0, chassisFrom = source->m_chassisQuota, chassisTo = g_ssDepotAvailabilityRecord.m_chassisQuota; chassis < 0x40; chassis++, chassisTo++, chassisFrom++ )
+   for( Int32 i = 0; i < 0x40; i++ )
    {
-      count = *chassisFrom;
+      count = source->m_chassisQuota[ i ];
       if( count > 0 )
-         *chassisTo += count;
+         g_ssDepotAvailabilityRecord.m_chassisQuota[ i ] += count;
    }
 }
```
