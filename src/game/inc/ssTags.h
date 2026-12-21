// Each id is the value the game's *.strings.cs gives the define; the comment is the dictionary text. Same
// decimal-in-parens form as darkstar.strings.h, so repeated definitions are identical.

#ifndef _SSTAGS_H_
#define _SSTAGS_H_

// ---- idabk ----
#define IDABK_EDIT_LABEL                         (143022)   // address book edit box for label
#define IDABK_EDIT_ADDRESS                       (143023)   // address book edit box for address
#define IDABK_EDIT_PORT                          (143024)   // address book edit box for port
#define IDABK_LBL_ADDRESS                        (143026)   // address book label for address edit box
#define IDABK_LBL_PORT                           (143027)   // address book label for port edit box

// ---- idaction ----
#define IDACTION_FIRE                            (500001)   // Fire Weapon
#define IDACTION_WEAPON_SELECT                   (500002)   // Select Weapon
#define IDACTION_WEAPON_GROUP_SELECT             (500003)   // Select Weapon Group
#define IDACTION_WEAPON_ADJ                      (500004)   // Select next/prev Weapon
#define IDACTION_WEAPON_GROUP_ADJ                (500005)   // Select next/prev Weapon Group
#define IDACTION_WEAPON_MODE_SELECT              (500006)   // Weapon Linking on/off
#define IDACTION_WEAPON_GROUP_TOGGLE             (500007)   // Toggle Weapon in/out of Group
#define IDACTION_REACTOR                         (500008)   // Reactor on/off
#define IDACTION_USE_REACTOR_CAPACITOR           (500009)   // Use Reactor Capacitor(if installed)
#define IDACTION_LOOK_X                          (500010)   // Look left/right
#define IDACTION_LOOK_Y                          (500011)   // Look up/down
#define IDACTION_LOOK_CENTER                     (500012)   // Look center
#define IDACTION_MOVE_X                          (500013)   // Strafe left/right
#define IDACTION_MOVE_Y                          (500014)   // Move forward/back
#define IDACTION_MOVE_Z                          (500015)   // Move up/down
#define IDACTION_PITCH                           (500016)   // Pitch up/down
#define IDACTION_YAW                             (500017)   // Turn left/right
#define IDACTION_ROLL                            (500018)   // Roll left/right
#define IDACTION_STOP                            (500019)   // Stop
#define IDACTION_SPEED                           (500020)   // Speed increase/decrease
#define IDACTION_TURBO                           (500021)   // Turbo Booster on/off
#define IDACTION_CROUCH                          (500022)   // Crouch on/off
#define IDACTION_CAMOUFLAGE                      (500023)   // Cloak on/off
#define IDACTION_TARGET_ADJ_ENEMY                (500026)   // Target next/prev Enemy
#define IDACTION_TARGET_ADJ_FRIENDLY             (500027)   // Target next/prev Friendly
#define IDACTION_TARGET_CLOSEST_ENEMY            (500028)   // Target Closest Enemy
#define IDACTION_TARGET_CLOSEST_FRIENDLY         (500029)   // Target Closest Friendly
#define IDACTION_TARGET_SELECTED                 (500030)   // Target Under Aim Reticle
#define IDACTION_SPOT                            (500032)   // Spot
#define IDACTION_DROP_MARKER                     (500033)   // Set Nav Marker
#define IDACTION_SCAN_TARGET                     (500034)   // Scan Target
#define IDACTION_SENSOR_MODE_TOGGLE              (500035)   // Toggle Active/Passive Radar Mode
#define IDACTION_SENSOR_RANGE_TOGGLE             (500036)   // Toggle Radar Range
#define IDACTION_SENSOR_RANGE_SET                (500037)   // Preset Radar Range
#define IDACTION_ECM_TOGGLE                      (500038)   // ECM on/off
#define IDACTION_THERMAL_DIFFUSER_TOGGLE         (500039)   // Thermal Diffuser on/off
#define IDACTION_SHIELD                          (500040)   // Shield on/off
#define IDACTION_SHIELD_ROTATION_SET             (500045)   // Preset Shield Direction
#define IDACTION_USE_SHIELD_CAPACITOR            (500046)   // Use Shield Capacitor(if installed)
#define IDACTION_NAVPOINT_NEXT                   (500050)   // Navpoint, select next
#define IDACTION_NAVPOINT_PREV                   (500051)   // Navpoint, select previous
#define IDACTION_NAVPOINT_SET                    (500052)   // Navpoint, select preset
#define IDACTION_NEXT                            (500072)   // Next
#define IDACTION_PREV                            (500073)   // Prev
#define IDACTION_TELL_TARGET                     (500081)   // Send Message to Target
#define IDACTION_TELL_TEAM                       (500082)   // Send Message to Your Team
#define IDACTION_TELL_ALL                        (500083)   // Send Message to Everyone
#define IDACTION_TOGGLE_CHAT_DISPLAY             (500084)   // Toggle Chat Display Size
#define IDACTION_QUICKCHAT                       (500086)   // Send a QuickChat
#define IDACTION_TOGGLE_SCOREBOARD               (500090)   // Scoreboard on/off
#define IDACTION_TOGGLE_HUD_CONFIG               (500091)   // Hud Config Mode on/off
#define IDACTION_TOGGLE_PREF_CONFIG              (500092)   // Preference Config Dialog on/off
#define IDACTION_REVERSE_THROTTLE                (500093)   // Toggle Forward/Reverse Throttle
#define IDACTION_ZOOM_SET                        (500094)   // Preset Zoom Factor
#define IDACTION_ZOOM_ADJ                        (500095)   // Adjust Zoom Factor in/out
#define IDACTION_CENTER_TURRET                   (500096)   // Center Turret
#define IDACTION_CENTER_BODY                     (500097)   // Center Body
#define IDACTION_GENERAL_COMMAND                 (500110)   // Activate Command Menu
#define IDACTION_ORDER_SQUADMATE_1               (500111)   // Order Squadmate 1
#define IDACTION_ORDER_SQUADMATE_2               (500112)   // Order Squadmate 2
#define IDACTION_ORDER_SQUADMATE_3               (500113)   // Order Squadmate 3
#define IDACTION_ORDER_ALL_SQUADMATES            (500114)   // Order All Squadmates
#define IDACTION_EXECUTE_ORDER                   (500115)   // Internal hud action command
#define IDACTION_TOGGLE_NAME_TAG                 (500120)   // Toggle Name Tag Above Vehicles
#define IDACTION_SET_NAME_TAG                    (500121)   // Set Name Tag Above Vehicles on/off
#define IDACTION_USE_SPECIAL                     (500130)   // Use Special Component
#define IDACTION_PAUSE                           (500131)   // Pause Game
#define IDACTION_ZOOM_MODE                       (500132)   // Zoom Mode
#define IDACTION_ME_MOD1                         (500133)   // $ME::Mod1 (control)
#define IDACTION_ME_MOD2                         (500134)   // $ME::Mod2 (shift)
#define IDACTION_ME_MOD3                         (500135)   // $ME::Mod3 (alt)
#define IDACTION_IGNORE_TOGGLE                   (500136)   // Ignore target chat on/off (1.004)
#define IDACTION_RESPAWN                         (500200)   // Respawn
#define IDACTION_EASY_CAMERA                     (500201)   // Use Easy Camera
#define IDACTION_FLY_CAMERA                      (500202)   // Use Fly Camera
#define IDACTION_ORBIT_CAMERA                    (500203)   // Use Orbit Camera
#define IDACTION_PILOT_CAMERA                    (500204)   // Use Pilot Camera
#define IDACTION_OUTLINE                         (500215)   // Render in Outline Mode
#define IDACTION_COLLISION_DETAIL                (500218)   // Render in Collision Detail
#define IDACTION_DROP_IN_GAME                    (500219)   // Drop in game
#define IDACTION_EXIT_SIM                        (500221)   // Exit from Sim
#define IDACTION_MAP_VIEW                        (500222)   // Display Map View
#define IDACTION_FLUSH_CHAT                      (500223)   // Flush Chat Sound Files (1.004)

// ---- idadm ----
#define IDADM_CONTROLLER                         (141801)   // controller
#define IDADM_PLAYER_LIST                        (141802)   // player list
#define IDADM_DIALOG_OK_BUTTON                   (141803)   // ok button for admin dialog

// ---- idadn ----
#define IDADN_DEFAULT_KEY_MAP                    (3000001)   // Keyboard_Mouse.cs
#define IDADN_DEFAULT_CAMPAIGN_MISSION           (3000002)   // Human
#define IDADN_CAMPAIGN_SORT_KEY_HUMAN            (3000003)   // Human
#define IDADN_CAMPAIGN_SORT_KEY_CYBRID           (3000004)   // Cybrid
#define IDADN_RENDER_SOFTWARE                    (3001005)   // Software
#define IDADN_RENDER_GLIDE                       (3001006)   // Glide
#define IDADN_RENDER_OPENGL                      (3001007)   // OpenGL
#define IDADN_DIK_ESCAPE                         (3001101)   // escape
#define IDADN_DIK_BACK                           (3001102)   // backspace
#define IDADN_DIK_TAB                            (3001103)   // tab
#define IDADN_DIK_RETURN                         (3001104)   // enter
#define IDADN_DIK_LCONTROL                       (3001105)   // lcontrol
#define IDADN_DIK_APOSTROPHE                     (3001106)   // quote
#define IDADN_DIK_LSHIFT                         (3001107)   // lshift
#define IDADN_DIK_COMMA                          (3001108)   // comma
#define IDADN_DIK_PERIOD                         (3001109)   // period
#define IDADN_DIK_RSHIFT                         (3001110)   // rshift
#define IDADN_DIK_MULTIPLY                       (3001111)   // numpad*
#define IDADN_DIK_LMENU                          (3001112)   // lalt
#define IDADN_DIK_SPACE                          (3001113)   // space
#define IDADN_DIK_CAPITAL                        (3001114)   // capslock
#define IDADN_DIK_F1                             (3001115)   // f1
#define IDADN_DIK_F2                             (3001116)   // f2
#define IDADN_DIK_F3                             (3001117)   // f3
#define IDADN_DIK_F4                             (3001118)   // f4
#define IDADN_DIK_F5                             (3001119)   // f5
#define IDADN_DIK_F6                             (3001120)   // f6
#define IDADN_DIK_F7                             (3001121)   // f7
#define IDADN_DIK_F8                             (3001122)   // f8
#define IDADN_DIK_F9                             (3001123)   // f9
#define IDADN_DIK_F10                            (3001124)   // f10
#define IDADN_DIK_F11                            (3001125)   // f11
#define IDADN_DIK_F12                            (3001126)   // f12
#define IDADN_DIK_F13                            (3001127)   // f13
#define IDADN_DIK_F14                            (3001128)   // f14
#define IDADN_DIK_F15                            (3001129)   // f15
#define IDADN_DIK_NUMLOCK                        (3001130)   // numlock
#define IDADN_DIK_SCROLL                         (3001131)   // scroll
#define IDADN_DIK_NUMPAD7                        (3001132)   // numpad7
#define IDADN_DIK_NUMPAD8                        (3001133)   // numpad8
#define IDADN_DIK_NUMPAD9                        (3001134)   // numpad9
#define IDADN_DIK_SUBTRACT                       (3001135)   // numpad-
#define IDADN_DIK_NUMPAD4                        (3001136)   // numpad4
#define IDADN_DIK_NUMPAD5                        (3001137)   // numpad5
#define IDADN_DIK_NUMPAD6                        (3001138)   // numpad6
#define IDADN_DIK_ADD                            (3001139)   // numpad+
#define IDADN_DIK_NUMPAD1                        (3001140)   // numpad1
#define IDADN_DIK_NUMPAD2                        (3001141)   // numpad2
#define IDADN_DIK_NUMPAD3                        (3001142)   // numpad3
#define IDADN_DIK_NUMPAD0                        (3001143)   // numpad0
#define IDADN_DIK_NUMPADEQUALS                   (3001144)   // numpadequals
#define IDADN_DIK_STOP                           (3001145)   // stop
#define IDADN_DIK_NUMPADENTER                    (3001146)   // numpadenter
#define IDADN_DIK_RCONTROL                       (3001147)   // rcontrol
#define IDADN_DIK_NUMPADCOMMA                    (3001148)   // numpadcomma
#define IDADN_DIK_DIVIDE                         (3001149)   // numpad/
#define IDADN_DIK_SYSRQ                          (3001150)   // sysreq
#define IDADN_DIK_RMENU                          (3001151)   // ralt
#define IDADN_DIK_HOME                           (3001152)   // home
#define IDADN_DIK_UP                             (3001153)   // up
#define IDADN_DIK_PRIOR                          (3001154)   // prior
#define IDADN_DIK_LEFT                           (3001155)   // left
#define IDADN_DIK_RIGHT                          (3001156)   // right
#define IDADN_DIK_END                            (3001157)   // end
#define IDADN_DIK_DOWN                           (3001158)   // down
#define IDADN_DIK_NEXT                           (3001159)   // next
#define IDADN_DIK_INSERT                         (3001160)   // insert
#define IDADN_DIK_DELETE                         (3001161)   // delete
#define IDADN_DIK_LWIN                           (3001162)   // win
#define IDADN_DIK_RWIN                           (3001163)   // win
#define IDADN_DIK_APPS                           (3001164)   // app
#define IDADN_DIK_MODIFIER_ALT                   (3003001)   // alt-
#define IDADN_DIK_MODIFIER_SHIFT                 (3003002)   // sift-
#define IDADN_DIK_MODIFIER_CTRL                  (3003003)   // ctrl-

// ---- idbmp ----
#define IDBMP_LOGO                               (160001)   // logo.bmp
#define IDBMP_SHIELDS                            (160012)   // shields.bmp
#define IDBMP_STR_CIRCLE                         (160013)   // strCircle.bmp
#define IDBMP_LIST_ARROW                         (160016)   // arwList.bmp
#define IDBMP_DAMAGE_SELF                        (160017)   // dam_self.bmp
#define IDBMP_DAMAGE_TAR                         (160018)   // dam_tar.bmp
#define IDBMP_DAMAGE_SELF_LOW                    (160022)   // dam_self_low.bmp
#define IDBMP_DAMAGE_TAR_LOW                     (160023)   // dam_tar_low.bmp
#define IDBMP_STR_CIRCLE_LOW                     (160025)   // strCircle_low.bmp
#define IDBMP_SHIELDS_LOW                        (160026)   // shields_low.bmp
#define IDBMP_PASSLOCK                           (160030)   // passLock.bmp
#define IDBMP_LOADING                            (160044)   // loadConnect.bmp
#define IDBMP_LIGHTNING_LOW                      (160045)   // lightning_low.bmp
#define IDBMP_LIGHTNING_HIGH                     (160046)   // lightning_high.bmp
#define IDBMP_BLACK                              (160048)   // black.bmp
#define IDBMP_DEDICATED                          (160049)   // transmit.bmp
#define IDBMP_CB_POP_UP_CRNR                     (160050)   // cb_popup.bmp
#define IDBMP_LOAD_CAP                           (160051)   // load_cap.bmp
#define IDBMP_WP_CIRCLE_FILLED                   (160052)   // hud_circle_f.bmp
#define IDBMP_WP_CIRCLE_OPEN                     (160053)   // hud_circle_o.bmp
#define IDBMP_SORT_ARROW                         (160054)   // sort_arrow.bmp
#define IDBMP_SORT_ARROW_HUD                     (160055)   // sort_arrow_hud.bmp
#define IDBMP_SP_BAR                             (160057)   // sp_bar.bmp
#define IDBMP_TW_CRNR                            (160058)   // hilite_crnr.bmp
#define IDBMP_SCANX_CYB_SMALL                    (160060)   // scannex_cyb_sml.bmp
#define IDBMP_SCANX_CYB_LARGE                    (160061)   // scannex_cyb_lg.bmp
#define IDBMP_SCANX_IMP_SMALL                    (160062)   // scannex_imp_sml.bmp
#define IDBMP_SCANX_IMP_LARGE                    (160063)   // scannex_imp_lg.bmp
#define IDBMP_SCANX_RBL_SMALL                    (160064)   // scannex_rbl_sml.bmp
#define IDBMP_SCANX_RBL_LARGE                    (160065)   // scannex_rbl_lg.bmp
#define IDBMP_ICON_WON                           (160135)   // icon_won.bmp
#define IDBMP_ICON_DYNAMIX                       (160136)   // icon_dyn.bmp
#define IDBMP_SL_CHECK_ON                        (160137)   // check_n_on.BMP
#define IDBMP_SL_CHECK_OFF                       (160138)   // check_n_off.BMP
#define IDBMP_PING_RED                           (160139)   // ping_red.bmp
#define IDBMP_PING_YELLOW                        (160140)   // ping_yellow.bmp
#define IDBMP_PING_GREEN                         (160141)   // ping_green.bmp
#define IDBMP_CYBRID_SCRAMBLE                    (160145)   // cybridScramble.bmp
#define IDBMP_HUMAN_SCRAMBLE                     (160146)   // humanScramble.bmp
#define IDBMP_HS_POPUP                           (160147)   // hs_popup.bmp
#define IDBMP_CS_POPUP                           (160148)   // cs_popup.bmp
#define IDBMP_HCB_POP_UP_CRNR                    (160149)   // hcb_popup.bmp
#define IDBMP_SCANX_ALLI_SMALL                   (160150)   // scannex_alli_sml.bmp
#define IDBMP_SCANX_ALLI_LARGE                   (160151)   // scannex_alli_lg.bmp
#define IDBMP_SCANX_INQU_SMALL                   (160152)   // scannex_inqu_sml.bmp
#define IDBMP_SCANX_INQU_LARGE                   (160153)   // scannex_inqu_lg.bmp
#define IDBMP_SCANX_MACH_SMALL                   (160154)   // scannex_mach_sml.bmp
#define IDBMP_SCANX_MACH_LARGE                   (160155)   // scannex_mach_lg.bmp
#define IDBMP_SCANX_MELAN_SMALL                  (160156)   // scannex_melan_sml.bmp
#define IDBMP_SCANX_MELAN_LARGE                  (160157)   // scannex_melan_lg.bmp
#define IDBMP_SCANX_NAVY_SMALL                   (160158)   // scannex_navy_sml.bmp
#define IDBMP_SCANX_NAVY_LARGE                   (160159)   // scannex_navy_lg.bmp
#define IDBMP_SCANX_ORBIT_SMALL                  (160160)   // scannex_orbit_sml.bmp
#define IDBMP_SCANX_ORBIT_LARGE                  (160161)   // scannex_orbit_lg.bmp
#define IDBMP_SCANX_VENUS_SMALL                  (160162)   // scannex_venus_sml.bmp
#define IDBMP_SCANX_VENUS_LARGE                  (160163)   // scannex_venus_lg.bmp
#define IDBMP_COLUMN_REPOS                       (160164)   // crepos.bmp
#define IDBMP_COLUMN_REPOS_HUD                   (160165)   // crepos_h.bmp
#define IDBMP_SHIELDS_SOLID                      (160166)   // shields_solid.bmp
#define IDBMP_SHIELDS_LOW_SOLID                  (160167)   // shields_low_solid.bmp
#define IDBMP_HS_POPUP_WIDE                      (160168)   // hs_popupwide.bmp
#define IDBMP_CS_POPUP_WIDE                      (160169)   // cs_popupwide.bmp
#define IDBMP_SCANX_POLICE_SMALL                 (160170)   // scannex_police_sml.bmp
#define IDBMP_SCANX_POLICE_LARGE                 (160171)   // scannex_police_lg.bmp
#define IDBMP_SCANX_PROV_SMALL                   (160172)   // scannex_prov_sml.bmp
#define IDBMP_SCANX_PROV_LARGE                   (160173)   // scannex_prov_lg.bmp
#define IDBMP_SCANX_DYSTOPIAN_SMALL              (160174)   // scannex_ds_sml.bmp
#define IDBMP_SCANX_DYSTOPIAN_LARGE              (160175)   // scannex_ds_lg.bmp
#define IDBMP_SCANX_CARDINAL_SMALL               (160176)   // scannex_cs_sml.bmp
#define IDBMP_SCANX_CARDINAL_LARGE               (160177)   // scannex_cs_lg.bmp
#define IDBMP_SCANX_CANN_SMALL                   (160179)   // scannex_cann_sml.bmp
#define IDBMP_SCANX_CANN_LARGE                   (160180)   // scannex_cann_lg.bmp
#define IDBMP_SCANX_BECK_SMALL                   (160181)   // scannex_beck_sml.bmp
#define IDBMP_SCANX_BECK_LARGE                   (160182)   // scannex_beck_lg.bmp
#define IDBMP_IRC_AWAY                           (160200)   // irc_icon_away.bmp
#define IDBMP_IRC_IGNORE                         (160201)   // irc_icon_ignore.bmp
#define IDBMP_IRC_LOCK                           (160202)   // irc_icon_lock.bmp
#define IDBMP_IRC_MESG                           (160203)   // irc_icon_mesg.bmp
#define IDBMP_IRC_OPER_SMALL                     (160204)   // irc_icon_oper.bmp
#define IDBMP_IRC_SPEC_SMALL                     (160206)   // irc_icon_spec.bmp
#define IDBMP_IRC_SPKR_SMALL                     (160208)   // irc_icon_spkr.bmp
#define IDBMP_MENU_CIRC_NORMAL                   (160210)   // circ_n.bmp
#define IDBMP_MENU_CIRC_DISABLED                 (160211)   // circ_d.bmp
#define IDBMP_MENU_CIRC_SELECTED                 (160212)   // circ_s.bmp
#define IDBMP_BITMAP_DEFAULT                     (169998)   // darkbmp.bmp
#define IDBMP_TR_FOOTPRINT                       (351520)   // tr_footprint.bmp
#define IDBMP_CY_FOOTPRINT                       (351522)   // cy_footprint.bmp

// ---- idbrd ----
#define IDBRD_QUERY_PANEL                        (140222)   // Query panel for broadcast dialog
#define IDBRD_NOTIFY_PANEL                       (140223)   // Notifying panel for broadcast dialog
#define IDBRD_DELAYED_SHUTDOWN                   (140224)

// ---- idbtn ----
#define IDBTN_WEA_ALL_CLEAR                      (142291)
#define IDBTN_WEA_ALL_COMMON                     (142292)
#define IDBTN_WEA_ALL_ALIEN                      (142293)
#define IDBTN_COM_ALL_CYBRID                     (142294)
#define IDBTN_COM_ALL_HUMAN                      (142295)
#define IDBTN_COM_ALL_COMMON                     (142296)
#define IDBTN_COM_ALL_ALIEN                      (142297)
#define IDBTN_COM_ALL_CLEAR                      (142298)
#define IDBTN_VEH_ALL_CYBRID                     (143006)
#define IDBTN_VEH_ALL_HUMAN                      (143007)
#define IDBTN_VEH_ALL_CLEAR                      (143008)
#define IDBTN_WEA_ALL_CYBRID                     (143009)
#define IDBTN_WEA_ALL_HUMAN                      (143010)

// ---- idcbx ----
#define IDCBX_CONNECTION_LIST                    (143016)   // connection combo box list

// ---- IDCH ----
#define IDCH_COMPUTER                            (455000)

// ---- idcmd ----
#define IDCMD_QUIT                               (120001)   // quit();

// ---- idcomedit ----
#define IDCOMEDIT_SHP_2M_CUBE                    (1000005)   // cube2.dts
#define IDCOMEDIT_SHP_2M_PYRM                    (1000008)   // pyrm2.dts
#define IDCOMEDIT_SHP_5M_ARROW_RED               (1000011)   // arrow5_r.dts
#define IDCOMEDIT_SHP_5M_ARROW_YELLOW            (1000014)   // arrow5_y.dts
#define IDCOMEDIT_ITG_CLASSNAME                  (1010001)   // Script Class:
#define IDCOMEDIT_ITG_INITIAL                    (1010002)   // Initally Enabled:
#define IDCOMEDIT_ITG_CONTACT_RATE               (1010003)   // Contact Rate (secs):
#define IDCOMEDIT_ITG_DIMENSIONS                 (1010004)   // Dimensions:
#define IDCOMEDIT_ITG_SPHERE                     (1010005)   // Is Sphere:
#define IDCOMEDIT_ITG_PLAYER                     (1010006)   // Collide w/ Players:
#define IDCOMEDIT_ITG_PROJECTILE                 (1010007)   // Collide w/ Projectiles:
#define IDCOMEDIT_ITG_VEHICLE                    (1010008)   // Collide w/ Vehicles:
#define IDCOMEDIT_ITG_SOUND                      (1010015)   // Sound ID:
#define IDCOMEDIT_ITG_CHANNEL                    (1010016)   // Channel:
#define IDCOMEDIT_ITG_FORCE                      (1010020)   // Force:

// ---- idcrv ----
#define IDCRV_WINDOW                             (141501)   // chat window control

// ---- idcsd ----
#define IDCSD_CONTROLLER                         (141601)   // chat send controller
#define IDCSD_DEST_ARRAY                         (141602)   // array of check box buttons which dictate the destination of 

// ---- idctr ----
#define IDCTR_TEAM_BMP_VIEW                      (140230)   // Team pic bitmap viewer

// ---- idcur ----
#define IDCUR_HAND                               (140502)   // hand.bmp,1,1
#define IDCUR_I_BEAM                             (140504)   // i_beam.bmp,3,14
#define IDCUR_GRAB                               (140506)   // grab.bmp,12,14
#define IDCUR_OPEN_HAND                          (140508)   // open_hand.bmp,12,14
#define IDCUR_CRYSTAL_BALL                       (140509)   // crystal_ball.bmp,11,18
#define IDCUR_COLUMN_RESIZE                      (140510)   // resize_titlebar.bmp,9,7
#define IDCUR_CLEAR                              (140511)   // empty.bmp,0,0
#define IDCUR_ATTACK                             (140512)   // curs_attack.pba,11,13,0.10
#define IDCUR_DEFEND                             (140513)   // curs_defend.pba,11,13,0.25
#define IDCUR_JOIN                               (140514)   // curs_join.pba,11,13,0.12
#define IDCUR_GOTO                               (140515)   // curs_goto.pba,11,22,0.15
#define IDCUR_NAV_BLUE                           (140516)   // icon_nav_blue.bmp,4,6
#define IDCUR_NAV_YELLOW                         (140517)   // icon_nav_yelo.bmp,4,6
#define IDCUR_NAV_RED                            (140518)   // icon_nav_red.bmp,4,6
#define IDCUR_NAV_PURPLE                         (140519)   // icon_nav_prpl.bmp,4,6

// ---- IDCV ----
#define IDCV_FIRST_HUMAN_CV                      (470000)
#define IDCV_MISSION_COMPLETE                    (470001)
#define IDCV_60SEC_WARN                          (470007)
#define IDCV_30SEC_WARN                          (470008)
#define IDCV_WEAPON_DESTROYED                    (470009)
#define IDCV_LOW_ENERGY                          (470010)
#define IDCV_SCANNING                            (470033)
#define IDCV_ECM_ON                              (470034)
#define IDCV_ECM_OFF                             (470035)
#define IDCV_TDIFF_ON                            (470036)
#define IDCV_TDIFF_OFF                           (470037)
#define IDCV_DES_SHIELD                          (470040)
#define IDCV_WRN_MISSILE                         (470041)
#define IDCV_MISSILE_LOCK                        (470042)
#define IDCV_TARGETED                            (470045)
#define IDCV_SHIELD_CRITICAL                     (470046)
#define IDCV_REACTOR_DESTROYED                   (470047)
#define IDCV_DAM_INTERNAL                        (470039)
#define IDCV_COMPUTER_DAMAGED                    (470048)
#define IDCV_LAST_HUMAN_CV                       (470199)
#define IDCV_FIRST_CYBRID_CV                     (470200)
#define IDCV_LAST_CYBRID_CV                      (470299)

// ---- iddbf ----
#define IDDBF_BTN_QUIT                           (144351)
#define IDDBF_BTN_CONTINUE                       (144353)
#define IDDBF_BTN_REPLAY                         (144354)
#define IDDBF_TXT_OUTCOME                        (144355)
#define IDDBF_SCROLL                             (144356)

// ---- iddef ----
#define IDDEF_WEAPON_DEBRIS                      (385000)   // matches creation of weapon debris into debris table
#define IDDEF_BUILDING_S_DEBRIS                  (385005)
#define IDDEF_BUILDING_M_DEBRIS                  (385006)
#define IDDEF_BUILDING_L_DEBRIS                  (385007)
#define IDDEF_BUILDING_XL_DEBRIS                 (385008)

// ---- iddlg ----
#define IDDLG_OK                                 (110001)   // Reserved dlg command
#define IDDLG_CANCEL                             (110002)   // Reserved dlg command
#define IDDLG_STATUS                             (110003)   // Status.dlg
#define IDDLG_ERROR                              (110004)   // Error.dlg
#define IDDLG_PASSWORD                           (110005)   // Password.dlg
#define IDDLG_GAME_INFO                          (110006)   // GameInfo.dlg
#define IDDLG_ADDR_EDIT                          (110007)   // AddrEdit.dlg
#define IDDLG_EXIT                               (110008)   // Exit.dlg
#define IDDLG_CONFIRM                            (110009)   // Confirm.dlg
#define IDDLG_SCORE_BOARD                        (110010)   // ScoreBoard.dlg
#define IDDLG_CHAT                               (110011)   // Chat.dlg
#define IDDLG_PRIORITY_MESSAGE                   (110012)   // PriorityMesg.dlg
#define IDDLG_PRIORITY_MESSAGE_HUD               (110013)   // PriorityMesgHud.dlg
#define IDDLG_SP_EXIT                            (110015)   // SPExit.dlg
#define IDDLG_SP_ERROR                           (110016)   // SPError.dlg
#define IDDLG_HUD_OBJECTIVES                     (110017)   // HudObjectives.dlg
#define IDDLG_FORCE_EXIT                         (110018)   // ForceExit.dlg
#define IDDLG_KEYMAP_SAVE                        (110019)   // KeyMapSave.dlg
#define IDDLG_INPUT_WIZARD                       (110020)   // InputWizard.dlg
#define IDDLG_SP_RECORD                          (110021)   // SPRecord.dlg
#define IDDLG_MP_RECORD                          (110022)   // MPRecord.dlg
#define IDDLG_BROADCAST                          (110023)   // Broadcast.dlg
#define IDDLG_IRC_CONNECT                        (110024)   // IRCConnect.dlg
#define IDDLG_KICK_BAN_CONFIRM                   (110025)   // KickBan.dlg
#define IDDLG_IRC_JOIN                           (110026)   // IRCJoin.dlg
#define IDDLG_IRC_AWAY                           (110027)   // IRCAway.dlg
#define IDDLG_IRC_INVITE                         (110028)   // IRCInvite.dlg
#define IDDLG_IRC_KICK                           (110029)   // IRCKick.dlg
#define IDDLG_IRC_BAN                            (110030)   // IRCBan.dlg
#define IDDLG_IRC_SERVER_EDIT                    (110032)   // IRCServerEdit.dlg
#define IDDLG_IRC_INVITED                        (110033)   // IRCInvited.dlg
#define IDDLG_INPUT_CONFLICT                     (110034)   // InputConflict.dlg
#define IDDLG_FORCE_EXIT_FAIL                    (110036)   // ForceExitFail.dlg
#define IDDLG_2ND_CD_REQUEST                     (110038)   // SecCDRequest.dlg
#define IDDLG_1ST_CD_REQUEST                     (110039)   // firstCDRequest.dlg
#define IDDLG_EITHER_CD_REQUEST                  (110040)   // eitherCDRequest.dlg

// ---- iddts ----
#define IDDTS_EXP_S                              (351260)   // fx_exp_sm.dts
#define IDDTS_SMOKE_TR                           (351303)   // fx_smoke_tr.dts
#define IDDTS_SMOKE_TR_T                         (351313)   // fx_smoke_trT.dts
#define IDDTS_SHOCK_M                            (351341)   // fx_shock_md.dts
#define IDDTS_DROP_POD_EXPLOSION                 (351353)   // fx_exp_pod.dts
#define IDDTS_NAVMARKER                          (351510)   // xNavPoint.dts
#define IDDTS_CY_DROP_POD_NEAR                   (351511)   // fx_cyPod.dts
#define IDDTS_CY_DROP_POD_NEAR_T                 (351512)   // fx_cyPodT.dts

// ---- idedt ----
#define IDEDT_DLG_TEXT                           (140005)   // dialog text edit box
#define IDEDT_TEAM_COMBAT_VALUE                  (140212)   // combat value per team
#define IDEDT_TEAM_MASS                          (140213)   // mass team

// ---- iderd ----
#define IDERD_TXT                                (140227)   // Error dialog text

// ---- idfcc ----
#define IDFCC_BTN_ACCEPT                         (142116)   // accept fire chain config
#define IDFCC_BTN_CANCEL                         (142117)   // ignore fire chain config
#define IDFCC_CONTROLLER                         (142118)   // the controller
#define IDFCC_BUTTON_0                           (142120)   // fire chain button 0

// ---- idfnt ----
#define IDFNT_HUD_LOW_RES_I                      (150084)   // hud_low_i.pft
#define IDFNT_HUD_HIGH_RES_I                     (150085)   // hud_high_i.pft
#define IDFNT_HUD_LOW_RES                        (150086)   // hud_low.pft
#define IDFNT_HUD_HIGH_RES                       (150087)   // hud_high.pft
#define IDFNT_HUD_LOW_RES_DIM                    (150088)   // hud_low_dim.pft
#define IDFNT_HUD_HIGH_RES_DIM                   (150089)   // hud_high_dim.pft
#define IDFNT_HUD_LOW_RES_GRAY                   (150090)   // hud_low_gray.pft
#define IDFNT_HUD_HIGH_RES_GRAY                  (150091)   // hud_high_gray.pft
#define IDFNT_HUD_LOW_RES_YELLOW                 (150092)   // hud_low_yellow.pft
#define IDFNT_HUD_HIGH_RES_YELLOW                (150093)   // hud_high_yellow.pft
#define IDFNT_HUD_LOW_RES_BLUE                   (150094)   // hud_low_blue.pft
#define IDFNT_HUD_HIGH_RES_BLUE                  (150095)   // hud_high_blue.pft
#define IDFNT_HUD_LOW_RES_PURPLE                 (150096)   // hud_low_purple.pft
#define IDFNT_HUD_HIGH_RES_PURPLE                (150097)   // hud_high_purple.pft
#define IDFNT_HUD_LOW_RES_RED                    (150098)   // hud_low_red.pft
#define IDFNT_HUD_HIGH_RES_RED                   (150099)   // hud_high_red.pft
#define IDFNT_FONTIS_10_1                        (151040)   // fontis10_1.pft
#define IDFNT_FONTIS_10_2                        (151041)   // fontis10_2.pft
#define IDFNT_FONTIS_10_3                        (151042)   // fontis10_3.pft
#define IDFNT_FONTIS_10_4                        (151043)   // fontis10_4.pft
#define IDFNT_FONTIS_10_5                        (151044)   // fontis10_5.pft
#define IDFNT_FONTIS_12_1                        (151060)   // fontis12_1.pft
#define IDFNT_FONTIS_12_2                        (151061)   // fontis12_2.pft
#define IDFNT_FONTIS_12_3                        (151062)   // fontis12_3.pft
#define IDFNT_FONTIS_12_4                        (151063)   // fontis12_4.pft
#define IDFNT_FONTIS_12_5                        (151064)   // fontis12_5.pft
#define IDFNT_FONTIS_13_1                        (151070)   // fontis13_1.pft
#define IDFNT_FONTIS_13_2                        (151071)   // fontis13_2.pft
#define IDFNT_FONTIS_13_5                        (151074)   // fontis13_5.pft
#define IDFNT_FONTIS_14_3                        (151082)   // fontis14_3.pft
#define IDFNT_FONTIS_16_1                        (151100)   // fontis16_1.pft
#define IDFNT_FONTIS_16_2                        (151101)   // fontis16_2.pft
#define IDFNT_FONTIS_16_5                        (151104)   // fontis16_5.pft
#define IDFNT_LUCIDA_7_1                         (152010)   // lucida7_1.pft
#define IDFNT_LUCIDA_7_2                         (152011)   // lucida7_2.pft
#define IDFNT_LUCIDA_7_3                         (152012)   // lucida7_3.pft
#define IDFNT_LUCIDA_7_4                         (152013)   // lucida7_4.pft
#define IDFNT_LUCIDA_7_5                         (152014)   // lucida7_5.pft
#define IDFNT_LUCIDA_7_6                         (152015)   // lucida7_6.pft
#define IDFNT_LUCIDA_7_3I                        (152017)   // lucida7_3i.pft
#define IDFNT_LUCIDA_8_1                         (152020)   // lucida8_1.pft
#define IDFNT_LUCIDA_8_2                         (152021)   // lucida8_2.pft
#define IDFNT_LUCIDA_8_3                         (152022)   // lucida8_3.pft
#define IDFNT_LUCIDA_8_5                         (152024)   // lucida8_5.pft
#define IDFNT_LUCIDA_9_1                         (152030)   // lucida9_1.pft
#define IDFNT_LUCIDA_9_2                         (152031)   // lucida9_2.pft
#define IDFNT_LUCIDA_9_3                         (152032)   // lucida9_3.pft
#define IDFNT_LUCIDA_9_4                         (152033)   // lucida9_4.pft
#define IDFNT_LUCIDA_9_5                         (152034)   // lucida9_5.pft
#define IDFNT_LUCIDA_9_6                         (152035)   // lucida9_6.pft
#define IDFNT_LUCIDA_9_3I                        (152036)   // lucida9_3i.pft
#define IDFNT_LUCIDA_10_1                        (152040)   // lucida10_1.pft
#define IDFNT_LUCIDA_10_2                        (152041)   // lucida10_2.pft
#define IDFNT_LUCIDA_10_3                        (152042)   // lucida10_3.pft
#define IDFNT_LUCIDA_10_5                        (152044)   // lucida10_5.pft
#define IDFNT_LUCIDA_10_6                        (152045)   // lucida10_6.pft
#define IDFNT_EDITOR                             (159996)   // mefont.pft
#define IDFNT_EDITOR_HILITE                      (159997)   // mefonthl.pft
#define IDFNT_FONT_DEFAULT                       (159998)   // darkfont.pft

// ---- idgih ----
#define IDGIH_CONTROLLER                         (142201)
#define IDGIH_RICH_TEXT                          (142202)
#define IDGIH_SCROLL_CONTENT                     (142203)

// ---- idgui ----
#define IDGUI_PLAY                               (100003)   // Play.gui
#define IDGUI_JOIN                               (100011)   // Join.gui
#define IDGUI_MAIN_MENU                          (100013)   // MainMenu.gui
#define IDGUI_LOADING                            (100014)   // Loading.gui
#define IDGUI_OPTIONS                            (100015)   // Options.gui
#define IDGUI_WAIT_ROOM                          (100019)   // WaitRoom.gui
#define IDGUI_REC_PLAYER                         (100021)   // RecPlayer.gui
#define IDGUI_SP_MAIN                            (100022)   // SPMain.gui
#define IDGUI_INTRO                              (100023)   // Intro.gui
#define IDGUI_OMNIWEB                            (100024)   // Omniweb.gui
#define IDGUI_SAVELOAD                           (100025)   // SaveLoad.gui
#define IDGUI_RECRUIT                            (100027)   // Recruit.gui
#define IDGUI_VEH_DEPOT                          (100028)   // VehDepot.gui
#define IDGUI_DEBRIEF                            (100029)   // Debrief.gui
#define IDGUI_SMKCIN                             (100030)   // SmkCin.gui
#define IDGUI_MAP_VIEW                           (100031)   // MapView.gui
#define IDGUI_INPUT_CONFIG                       (100032)   // InputConfig.gui
#define IDGUI_TRAINING                           (100033)   // Training.gui
#define IDGUI_SCRAMBLE                           (100035)   // Scramble.gui
#define IDGUI_TUTORIAL                           (100036)   // Tutorial.gui

// ---- idhelp ----
#define IDHELP_SP_SQUADMATE_SUMMARY              (130801)   // <JC>Click to see a squadmate summary.
#define IDHELP_SP_VEHICLE_SUMMARY                (130802)   // <JC>Click to see a vehicle summary.
#define IDHELP_SP_MISSION_BRIEF                  (130807)   // <JC>Click to go to the mission briefing.
#define IDHELP_SP_VEHICLE_DEPOT                  (130815)   // <JC>Click to go to the vehicle depot to select a vehicle for
#define IDHELP_SP_VEHICLE_EMPTY                  (130822)   // <JC>Click to bring up vehicle selection options
#define IDHELP_SP_PLAYER_EMPTY                   (130823)   // <JC>Click to bring up squadmate selection options

// ---- idhmp ----
#define IDHMP_BASIC                              (143011)   // basic options
#define IDHMP_ADVANCED                           (143012)   // advanced options
#define IDHMP_VEHICLE                            (143013)   // vehicle options
#define IDHMP_WEAPON                             (143018)   // weapon options
#define IDHMP_COMPONENT                          (143019)   // component options

// ---- idhmt ----
#define IDHMT_BASIC                              (143001)   // basic options
#define IDHMT_ADVANCED                           (143002)   // advanced options
#define IDHMT_VEHICLE                            (143003)   // vehicle options
#define IDHMT_WEAPON                             (143004)   // weapon options
#define IDHMT_COMPONENT                          (143005)   // component options

// ---- idhud ----
#define IDHUD_GEN_RADAR                          (140202)   // radar
#define IDHUD_AIM_RET                            (140203)   // aim reticle
#define IDHUD_WEAPON                             (140204)   // weapon disp
#define IDHUD_SELECT                             (140205)   // hud select
#define IDHUD_SHIELD                             (140206)   // shield
#define IDHUD_DAMAGE                             (140207)   // damage disp
#define IDHUD_TARGET                             (140208)   // target damage disp
#define IDHUD_SIM_PREF                           (140209)   // sim preferences
#define IDHUD_CHAT_RECIEVE                       (140210)   // chat recieve disp
#define IDHUD_INTERNALS                          (140214)   // internal damage display
#define IDHUD_TIMER1                             (140215)   // hud timer 1
#define IDHUD_TIMER2                             (140216)   // hud timer 2
#define IDHUD_TIMER3                             (140217)   // hud timer 3
#define IDHUD_COMMAND                            (140218)   // Command orders
#define IDHUD_DLG_OBJECTIVE                      (140219)   // Objectives dialog

// ---- idicc ----
#define IDICC_CBX_ACTION_MAP_TYPE                (144601)
#define IDICC_BTN_EXIT                           (144602)
#define IDICC_BTN_SAVE                           (144603)
#define IDICC_BTN_ADD                            (144604)
#define IDICC_BTN_DELETE                         (144605)
#define IDICC_BTN_EDIT                           (144606)
#define IDICC_ACTION_LIST                        (144607)
#define IDICC_BTN_SAVE_ACCEPT                    (144609)
#define IDICC_EDT_SAVE                           (144611)
#define IDICC_LST_KEY_MAPS                       (144612)
#define IDICC_LST_ACTIONS                        (144613)
#define IDICC_PNL_ADD                            (144614)
#define IDICC_PNL_DETECT                         (144615)
#define IDICC_BTN_PNL_CONTINUE                   (144616)
#define IDICC_BTN_PNL_BACK                       (144617)
#define IDICC_BTN_PNL_DETECT_AGAIN               (144619)
#define IDICC_TXT_DEVICE                         (144620)
#define IDICC_TXT_OBJ                            (144621)
#define IDICC_PNL_CONFIRM_MULT_DETECT            (144622)
#define IDICC_PNL_ACCEPT                         (144623)
#define IDICC_PNL_MAKE_ADVANCED                  (144624)
#define IDICC_PNL_AXIS_ADVANCED                  (144626)
#define IDICC_BTN_HAT_MAKE                       (144627)
#define IDICC_BTN_HAT_AXIS                       (144628)
#define IDICC_BTN_PNL_ACCEPT                     (144629)
#define IDICC_GRP_ACTION_CHECKBOXES              (144630)
#define IDICC_EDT_MAKE                           (144633)
#define IDICC_EDT_BREAK                          (144634)
#define IDICC_EDT_DEADZONE                       (144635)
#define IDICC_EDT_SCALE                          (144636)
#define IDICC_BTN_FLIPPED                        (144637)
#define IDICC_BTN_CENTERED                       (144638)
#define IDICC_BTN_LINEAR                         (144639)
#define IDICC_BTN_SQUARED                        (144640)
#define IDICC_BTN_CUBED                          (144641)

// ---- idira ----
#define IDIRA_EDT_AWAY                           (144327)
#define IDIRA_WRP_TEXT                           (144328)

// ---- idirb ----
#define IDIRB_CTL_EDT_BAN                        (144371)
#define IDIRB_CTL_LBX_BAN                        (144372)
#define IDIRB_CTL_BTN_BAN                        (144373)
#define IDIRB_CTL_BTN_UNBAN                      (144374)

// ---- idirc ----
#define IDIRC_BAN_ADDRESS                        (131127)   // Please enter the address of the person you wish to ban
#define IDIRC_UNBAN_ADDRESS                      (131128)   // Please enter the address of the person you wish to unban
#define IDIRC_MENUOPT_WHOIS_USER                 (144301)
#define IDIRC_MENUOPT_PRIVATE_CHAT               (144302)
#define IDIRC_MENUOPT_PING_USER                  (144303)
#define IDIRC_MENUOPT_CHANNEL_PROPERTIES         (144304)
#define IDIRC_MENUOPT_BAN                        (144305)
#define IDIRC_MENUOPT_KICK                       (144306)
#define IDIRC_LST_CHANNELS                       (144307)
#define IDIRC_LST_PEOPLE                         (144308)
#define IDIRC_FMT_MESSAGES                       (144309)
#define IDIRC_EDT_MESSAGE                        (144310)
#define IDIRC_BTN_OPTIONS                        (144311)
#define IDIRC_BTN_JOIN                           (144312)
#define IDIRC_MENUOPT_LEAVE                      (144313)
#define IDIRC_MENUOPT_IGNORE                     (144314)
#define IDIRC_MENUOPT_INVITE                     (144315)
#define IDIRC_BTN_WHISPER                        (144316)
#define IDIRC_BTN_ACTION                         (144317)
#define IDIRC_MENUOPT_AWAY                       (144318)
#define IDIRC_MENUOPT_OPER                       (144319)
#define IDIRC_BTN_EXIT                           (144320)
#define IDIRC_FMT_CHANNEL                        (144321)
#define IDIRC_SCR_MESSAGES                       (144322)
#define IDIRC_MENUOPT_SPEC                       (144323)
#define IDIRC_MENUOPT_SPKR                       (144324)
#define IDIRC_PART_PRIVATE                       (1020229)   // <F4>%s (%s) has disconnected from IRC.
#define IDIRC_JOIN                               (1060000)   // <f4>%s (%s) has joined the conversation.
#define IDIRC_PART                               (1060002)   // <f4>%s (%s) has left the conversation.
#define IDIRC_NICK                               (1060003)   // <f4>%s is now known as %s.
#define IDIRC_SAYS                               (1060004)   // <f1>%s says:<f4> %s
#define IDIRC_SAYS_ME                            (1060005)   // <f2>%s says:<f4> %s
#define IDIRC_ACTION                             (1060006)   // <f6>%s %s
#define IDIRC_NOTICE                             (1060007)   // <f4>NOTICE FROM %s: %s
#define IDIRC_KICK                               (1060008)   // <f5>Host %s kicks %s out of the chat room, saying \\ //
#define IDIRC_IGNORE                             (1060010)   // <f4>You are now ignoring %s.
#define IDIRC_NO_IGNORE                          (1060011)   // <f4>You are no longer ignoring %s.
#define IDIRC_OPERATOR                           (1060012)   // <f4>%s made you an operator.
#define IDIRC_SPEAKER                            (1060013)   // <f4>%s made you a speaker.
#define IDIRC_SPECTATOR                          (1060014)   // <f4>%s made you a spectator.
#define IDIRC_WHO_REPLY                          (1060015)   // <f4>WHO %s: %s@%s (%s) connected to server %s.
#define IDIRC_CHANNEL                            (1060016)   // <f4>%03d %s -- %s
#define IDIRC_AWAY                               (1060017)   // <f4>%s is away: %s.
#define IDIRC_RETURNED                           (1060018)   // <f4>%s has returned.
#define IDIRC_MOTD                               (1060019)   // <f4>%s
#define IDIRC_ERROR                              (1060020)   // <f5>%s
#define IDIRC_PING                               (1060021)   // <f4>%s roundtrip delay: %d seconds.
#define IDIRC_WHOIS_IDLE_M                       (1060023)   // <f4>%s has been idle for %d minute(s) and %d second(s).
#define IDIRC_WHOIS_IDLE_S                       (1060024)   // <f4>%s has been idle for %d second(s).
#define IDIRC_VERSION                            (1060025)   // <f4>%s's version: %s.
#define IDIRC_JOIN_IP_MESSAGE                    (1060026)   // left to play %s on server %s [%s:%d%d]
#define IDIRC_CONNECTING_SOCKET                  (1060200)   // <f4>Connecting to %s:%d ...
#define IDIRC_CONNECTING_IRC                     (1060201)   // <f4>Logging into chat server.
#define IDIRC_CONNECTING_WAITING                 (1060202)
#define IDIRC_CONNECTING_DONE                    (1060203)   // <f4>Successfully connected to %s:%d.
#define IDIRC_CONNECTED                          (1060204)   // <f4>Connected to %s.
#define IDIRC_RECONNECT                          (1060205)   // <f4>Try %d.  Attempting to reconnect to %s.
#define IDIRC_DISCONNECTED                       (1060206)   // <f4>Disconnect successful.
#define IDIRC_ERR_DROPPED                        (1060207)   // <f5>NOTICE: You have been disconnected from %s.
#define IDIRC_ERR_CONNECT                        (1060208)   // <f5>NOTICE: Could not connect to %s.
#define IDIRC_ERR_HOSTNAME                       (1060209)   // <f5>NOTICE: Could not resolve address %s.
#define IDIRC_ERR_SET_NICK                       (1060210)   // <f5>NOTICE: Your Nick and Full Name must be set before conne
#define IDIRC_ERR_RECONNECT                      (1060212)   // <f5>NOTICE: Unable to reconnect to server %s.
#define IDIRC_CHANNEL_LIST                       (1060213)
#define IDIRC_ERR_NICK_IN_USE                    (1060214)   // <f5>NOTICE: Nickname (%s) is already in use.
#define IDIRC_ERR_TIMEOUT                        (1060215)   // <f5>NOTICE: Connection failed. The server did not respond.
#define IDIRC_BANNED_CH                          (1060216)   // <f4>Cannot join %s: you have been banned.
#define IDIRC_BANNED_SERVER                      (1060217)   // <f4>You have been banned from this server.
#define IDIRC_INVITE_ONLY                        (1060218)   // <f4>Cannot join %s: room is invite only.
#define IDIRC_CHANNEL_FULL                       (1060219)   // <f4>Cannot join %s: room is full.
#define IDIRC_CHANNEL_FLAGS                      (1060220)
#define IDIRC_INVITED                            (1060221)
#define IDIRC_UNAWAY_REPLY                       (1060222)   // <F4>You are no longer marked as being away.
#define IDIRC_NOWAWAY_REPLY                      (1060223)   // <F4>You have been marked as being away.
#define IDIRC_NO_TOPIC                           (1060224)   // <F4>%s: No topic is set.
#define IDIRC_INVITE_REPLY                       (1060225)   // <F4>You have invited %s to room %s.
#define IDIRC_BAN_LIST                           (1060226)
#define IDIRC_END_OF_WHO                         (1060227)   // <F4>End of WHO list.
#define IDIRC_CHANNEL_HAS_KEY                    (1060228)   // <F4>Cannot join %s: invalid key.

// ---- idird ----
#define IDIRD_CBX_SERVERS                        (144341)
#define IDIRD_EDT_NICKNAME                       (144343)
#define IDIRD_EDT_REALNAME                       (144344)
#define IDIRD_CHK_AUTORECONNECT                  (144345)
#define IDIRD_CHK_SHOW_JOIN_LEAVE                (144347)

// ---- idiri ----
#define IDIRI_CTL_TXT_INVITE                     (144361)
#define IDIRI_CTL_BTN_IGNORE                     (144362)

// ---- idirj ----
#define IDIRJ_EDT_CHANNEL                        (144332)
#define IDIRJ_FLS_CHANNELS                       (144333)
#define IDIRJ_FFS_CHANNELS                       (144334)
#define IDIRJ_CBX_LISTALL                        (144335)
#define IDIRJ_EDT_PASSWORD                       (144336)

// ---- idirp ----
#define IDIRP_CTL_EDT_TOPIC                      (144381)
#define IDIRP_CTL_CHK_MODERATED                  (144382)
#define IDIRP_CTL_CHK_SET_TOPIC_ANYONE           (144383)
#define IDIRP_CTL_CHK_INVITE_ONLY                (144384)
#define IDIRP_CTL_CHK_HIDDEN                     (144385)
#define IDIRP_CTL_CHK_PRIVATE                    (144386)
#define IDIRP_CTL_CHK_SET_USER_LIMIT             (144387)
#define IDIRP_CTL_EDT_USER_LIMIT                 (144388)
#define IDIRP_CTL_CHK_SET_PASSWORD               (144389)
#define IDIRP_CTL_EDT_PASSWORD                   (144390)
#define IDIRP_CTL_WRP_BANNER                     (144391)

// ---- iditg ----
#define IDITG_BMP_FILE_NAME                      (110065)   // BMP File Name:
#define IDITG_SIMOBJECT_NAME                     (110066)   // Object Name:
#define IDITG_HERC_NAME                          (400004)   // Herc Name:
#define IDITG_HERC_ID                            (400005)   // Herc ID:
#define IDITG_HERC_POSITION                      (400006)   // Herc Position:
#define IDITG_HERC_ROTATION                      (400007)   // Herc Rotation:
#define IDITG_BMA_TAG                            (400011)   // BMA Tag:
#define IDITG_SNOW_INTENSITY                     (400015)   // Snowfall Intensity
#define IDITG_SNOW_WIND                          (400016)   // Snowfall wind direction
#define IDITG_YES_MESG                           (400017)   // Yes mesg tag:
#define IDITG_NO_MESG                            (400018)   // No mesg tag:
#define IDITG_LOW_RES                            (400019)   // Low Resolution Resrc:
#define IDITG_HIGH_RES                           (400020)   // High Resolution Resrc:
#define IDITG_SOLID_BACKGROUND                   (400022)   // Use solid background:
#define IDITG_TARGETABLE                         (400025)   // Targetable:
#define IDITG_SMACK_TAG                          (400026)   // Smacker Tag:
#define IDITG_LOOP                               (400027)   // Loop:
#define IDITG_PRELOAD                            (400028)   // Preload:
#define IDITG_PALSTART                           (400029)   // Place at pal index:
#define IDITG_PALCOLORS                          (400030)   // Colors used:
#define IDITG_STRETCH                            (400031)   // Stretch to Fit:
#define IDITG_LOW_BMP_TAG                        (400032)   // Low Res Bmp Tag:
#define IDITG_HIGH_BMP_TAG                       (400033)   // High Res Bmp Tag:
#define IDITG_REL_POSITION                       (400034)   // Relative Position:
#define IDITG_NAV_COLOR                          (400035)   // Navigation Point Team Color:
#define IDITG_NAV_OWNER                          (400036)   // Team (-1 = all teams can see it):
#define IDITG_SHAPECOLLFACES                     (400039)   // Shape uses Face collision:
#define IDITG_HULKCOLLFACES                      (400040)   // Hulk uses Face collision:
#define IDITG_ISSHAPETRANSPARENT                 (400041)   // Shape is Transparent (or Trans.):
#define IDITG_DISABLECOLLISIONS                  (400042)   // Disable Collisions:
#define IDITG_TARGETPRIORITY                     (400043)   // Priority (0-15), highest targets first in group
#define IDITG_SHORTNAME                          (400044)   // Short Name
#define IDITG_LONGNAME                           (400045)   // Long (detailed) Name
#define IDITG_METER_TYPE                         (400046)   // Meter Type:
#define IDITG_DRAGABLE                           (400047)   // Dragable:
#define IDITG_NAV_NAME                           (400048)   // Navigation Point name:
#define IDITG_SKIN_NAME                          (400053)   // Skin Name:
#define IDITG_INIT_POWER                         (400056)   // Power On at Startup
#define IDITG_TEAM                               (400057)   // Team:
#define IDITG_SENSORABLE                         (400058)   // Sensorable
#define IDITG_MOVIE_DONE_TAG                     (400059)   // Movie Done Tag:
#define IDITG_TURRET_FIRE_NAME                   (400060)   // Bayes Network for Firing:
#define IDITG_TURRET_VELOCITY                    (400062)   // rotational velocity Rad/s:
#define IDITG_TURRET_SKILL                       (400063)   // Skill (0-1):
#define IDITG_TURRET_ACCURACY                    (400064)   // Accuracy (0-1):
#define IDITG_TURRET_ACT_DIST                    (400065)   // Activation distance:
#define IDITG_TURRET_DEACT_BUFF                  (400066)   // Distance beyond Activate to Deactivate:
#define IDITG_TURRET_TARGET_FREQ                 (400071)   // Target selection......... Frequency:
#define IDITG_TURRET_TRACK_FREQ                  (400072)   // Target tracking update... Frequency:
#define IDITG_TURRET_FIRE_FREQ                   (400073)   // Firing evaluation........ Frequency:
#define IDITG_TURRET_RELOAD_FREQ                 (400074)   // Reload/rearm turret......... Period:
#define IDITG_BW_FIRE_NET                        (400081)   // Edit: Fire Weapons Network
#define IDITG_NAV_ACTIVE                         (400085)   // Active
#define IDITG_DODEBRIS                           (400090)   // Produce debris?
#define IDITG_EXPLODEIMPULSE                     (400091)   // Explosion impulse:
#define IDITG_DEBRISTIMEOUT                      (400092)   // Debris timeout:
#define IDITG_DEBRISFALLTHRU                     (400093)   // Debris fall through terrain?
#define IDITG_FIRETAG                            (400094)   // Fire tag:
#define IDITG_FIREOFFSET                         (400095)   // Fire offset:
#define IDITG_FIREDURATION                       (400096)   // Fire duration:
#define IDITG_FIREDAMAGETHRESH                   (400097)   // Set fire when this much damage left:
#define IDITG_FIREDAMAGERATE                     (400098)   // Rate of damage when on fire:
#define IDITG_FIRENOANIM                         (400099)   // Stop animation on fire?
#define IDITG_IMPULSEOFFSET                      (400100)   // Impulse offset:
#define IDITG_DEBRIS_EXP_PROB                    (400101)   // Probability explode on contact:
#define IDITG_DEBRIS_ELASTIC                     (400102)   // Debris elasticity:
#define IDITG_DEBRIS_SINK                        (400103)   // Debris sink depth:
#define IDITG_EXPOFFSET                          (400104)   // Explosion offset:
#define IDITG_EXPTIME                            (400105)   // Explosion time:
#define IDITG_FIRETIME                           (400106)   // Fire start delay:
#define IDITG_HULKFROM                           (400107)   // Hulk from shape?
#define IDITG_BLAST                              (400108)   // Blast Damage:
#define IDITG_MOUNTPOINT1                        (400121)   // Mount Point #1
#define IDITG_CURMAXTOPSPEED                     (400140)   // Current/Max Top Speed
#define IDITG_CURMAXMASS                         (400141)   // Current/Max Mass
#define IDITG_CURMAXENERGY                       (400142)   // Current/Max Energy
#define IDITG_DRAWSHADOW                         (400143)   // Draw Shadow
#define IDITG_SHADOWPERIOD                       (400144)   // Shadow Animation Period:
#define IDITG_FOV                                (400200)   // Field of View (degrees):
#define IDITG_VELOCITY                           (400201)   // Velocity (m/s):
#define IDITG_TANGENT                            (400202)   // Tangent to Curve
#define IDITG_NORMAL                             (400203)   // Normal to Curve
#define IDITG_WIN_STLYE                          (402000)   // Win style:
#define IDITG_WIN_TITLE_MARGIN                   (402001)   // Title margin:
#define IDITG_WIN_LIGHT_WINDOW                   (402002)   // Light Window:
#define IDITG_WIN_DARK_WINDOW                    (402003)   // Dark Window:
#define IDITG_WIN_LIGHT_TITLE_WIN                (402004)   // Light Title Window:
#define IDITG_WIN_DARK_TITLE_WIN                 (402005)   // Dark Title Window:
#define IDITG_WIN_LIGHT_RND_PANEL                (402006)   // Light Rounded Panel:
#define IDITG_WIN_DARK_RND_PANEL                 (402007)   // Dark Rounded Panel:
#define IDITG_WIN_LIGHT_PANEL                    (402008)   // Light Panel:
#define IDITG_WIN_DARK_PANEL                     (402009)   // Dark Panel:
#define IDITG_BTN_STYLE                          (402010)   // Button style:
#define IDITG_BTN_MAIN_SMALL                     (402011)   // Main Small
#define IDITG_BTN_MAIN_MEDIUM                    (402012)   // Main Medium
#define IDITG_BTN_MAIN_LARGE                     (402013)   // Main Large
#define IDITG_BTN_KNOB_LARGE                     (402016)   // Knob Large
#define IDITG_BTN_CHECK_BOX                      (402017)   // Check Box
#define IDITG_BTN_FIRE_CHAIN                     (402018)   // Fire Chain
#define IDITG_BTN_BMP                            (402019)   // Bmp
#define IDITG_BTN_CELL                           (402020)   // Cell
#define IDITG_FRAME_STYLE                        (402021)   // Frame Style
#define IDITG_EMPTY_BMP_TAG                      (402022)   // Empty BMP Tag:
#define IDITG_PALETTE_START                      (402023)   // Palette Start:
#define IDITG_PALETTE_END                        (402024)   // Palette End:
#define IDITG_HISTORY_SIZE                       (402025)   // History Size:
#define IDITG_SSP_DAMAGEDISTRIBUTION             (1010100)   // Damage Distribution:
#define IDITG_SSP_DAMAGEFORWARDATTEN             (1010101)   // Damage Forward Attenuation:
#define IDITG_SSP_DESTRUCTEVENT                  (1010102)   // Destruction Event:
#define IDITG_SSP_DESTRUCTIONDAMAGE              (1010103)   // Destruction Damage:
#define IDITG_SSP_SUSTAINABLEDAMAGE              (1010104)   // Sustainable Damage:
#define IDITG_SSP_CURRENTDAMAGE                  (1010105)   // Current Damage:
#define IDITG_SSP_INDESTRUCTIBLE                 (1010106)   // Indestructible:
#define IDITG_SSP_DESTROYED                      (1010107)   // Is Destroyed:
#define IDITG_SSP_EXPLOSIONTAG                   (1010108)   // Explosion Tag:
#define IDITG_SSP_TESTSPAWNEXP                   (1010109)   // Test Spawn Explosion
#define IDITG_SSP_LOCALLYCONSERVEDAMAGE          (1010110)   // Locally conserve damage:
#define IDITG_SSP_GLOBALLYCONSERVEDAMAGE         (1010111)   // Globally conserve damage:
#define IDITG_STSS_SEQUENCE0_AUTOSTART           (1010300)   // (Sequence01) AutoStart:
#define IDITG_STSS_SEQUENCE0_DURATION            (1010302)   // Duration:
#define IDITG_STSS_SHAPEFILENAME                 (1010324)   // Shape File Name:
#define IDITG_STSS_HULKFILENAME                  (1010325)   // Hulk File Name:
#define IDITG_SIS_ISCONTAINER                    (1010400)   // Is Container:
#define IDITG_SIS_INITIALSTATE                   (1010401)   // Initial State:
#define IDITG_SIS_DESTROYEDSTATE                 (1010402)   // Destroyed State:
#define IDITG_SIS_LIGHTSTATE                     (1010403)   // Light State:
#define IDITG_SIS_ACTIVEINIT                     (1010404)   // Active on Init:
#define IDITG_SIS_ANIMTIME                       (1010405)   // Animation Time:
#define IDITG_SIS_MAXLIGHTUPDATEPERSEC           (1010406)   // Maximum Light Update Hz:
#define IDITG_SIS_DISABLECOLLISIONS              (1010407)   // Disable Collisions:
#define IDITG_SV_POSITION                        (1010500)   // Box Position:
#define IDITG_SV_DIMENSIONS                      (1010501)   // Box Dimensions:
#define IDITG_SV_TEXTURE_SCALE                   (1010502)   // Texture Scale:
#define IDITG_SV_TRANS_LEVEL                     (1010503)   // Translucency Level:
#define IDITG_SV_ANIM_SCALE                      (1010504)   // Anim Cycles / Sec:
#define IDITG_SV_TOGGLES                         (1010505)   // Flags (upper=ON):
#define IDITG_SV_TOGGLE_STR                      (1010506)   // Top Down Left Right Front Back:
#define IDITG_SV_TOGGLE_PARSE_UPPER              (1010507)   // TDLRFB:
#define IDITG_SV_TOGGLE_PARSE_LOWER              (1010508)   // tdlrfb:
#define IDITG_SV_BOX_EXTRA                       (1010509)   // Box Extra:
#define IDITG_SV_CURRENT_VEL                     (1010510)   // Vel. of Current:
#define IDITG_SV_CURRENT_DRAG                    (1010511)   // Drag of Current:
#define IDITG_SV_DENSITY                         (1010512)   // Density:
#define IDITG_SV_DAMAGE                          (1010513)   // Damage / Sec:
#define IDITG_SV_DML_FNAME                       (1010514)   // Material List:
#define IDITG_SV_OBJECT_TYPE                     (1010515)   // Object Type:
#define IDITG_SV_CONTAINER_DRAG                  (1010516)   // Container Drag:
#define IDITG_SV_BOX_DIVISIONS                   (1010517)   // Number of Divisions:
#define IDITG_SV_TYPE_WATER                      (1010520)   // Water
#define IDITG_VOLUME_NAME                        (1100002)   // Volume Name:
#define IDITG_WILL_GHOST                         (1100003)   // Will Ghost:
#define IDITG_POS_TOP_LEFT                       (1100006)   // Pos TopLeft (x,y):
#define IDITG_EXTENT_DIM                         (1100007)   // Extent (width,height):
#define IDITG_CONTROL_ID                         (1100008)   // Control ID:
#define IDITG_HORIZONTAL_SIZING                  (1100009)   // Horizontal Sizing:
#define IDITG_VERTICAL_SIZING                    (1100010)   // Vertical Sizing:
#define IDITG_VISIBLE                            (1100011)   // Visible:
#define IDITG_ACTIVE                             (1100012)   // Active:
#define IDITG_MESSAGE_TAG                        (1100013)   // Message Tag:
#define IDITG_BMP_TAG                            (1100014)   // Bmp Tag:
#define IDITG_BMP_TRANSPARENT                    (1100015)   // Bmp Transparent:
#define IDITG_PAL_TAG                            (1100016)   // Pal Tag:
#define IDITG_FONTNAME_TAG                       (1100018)   // FontName Tag:
#define IDITG_HL_FONTNAME_TAT                    (1100019)   // HL FontName Tag:
#define IDITG_TEXT_TAG                           (1100020)   // Text Tag:
#define IDITG_TEXT                               (1100021)   // Text:
#define IDITG_ALIGNMENT                          (1100022)   // Alignment (0-2):
#define IDITG_TEXT_V_POS_DELTA                   (1100023)   // Text V Pos Delta:
#define IDITG_PRODUCE_3D_EVENTS                  (1100024)   // Produce 3D Events:
#define IDITG_INITIAL_ALARM                      (1100025)   // Initial Alarm:
#define IDITG_REPEAT_ALARM                       (1100026)   // Repeat Alarm:
#define IDITG_PBA_TAG                            (1100027)   // Bitmap Array Tag:
#define IDITG_HANDLE_ARROW_KEYS                  (1100028)   // Handle Arrow Keys:
#define IDITG_ENUMERATE_LIST                     (1100029)   // Enumerate List:
#define IDITG_NO_DUPLICATES                      (1100030)   // Don't allow Duplicates:
#define IDITG_VISIBILITY_DIST                    (1100031)   // Visible Distance:
#define IDITG_HAZE_DIST                          (1100032)   // Haze Distance:
#define IDITG_PERSPECTIVE_DIST                   (1100033)   // Perspective Distance:
#define IDITG_SCREEN_SIZE                        (1100034)   // Screen Size:
#define IDITG_GRID_FILE_NAME                     (1100035)   // Grid File Name:
#define IDITG_MATERIAL_LIST_TAG                  (1100036)   // Material List Tag:
#define IDITG_TERRAIN_CONTEXT_POS                (1100037)   // Context Position:
#define IDITG_TERRAIN_GRAVITY                    (1100039)   // Gravity:
#define IDITG_TERRAIN_DRAG                       (1100040)   // Drag:
#define IDITG_TERRAIN_HEIGHT                     (1100041)   // Height:
#define IDITG_PALETTE_NAME                       (1100050)   // Palette Name:
#define IDITG_OWN_OBJECTS                        (1100051)   // Owns Objects:
#define IDITG_HAZE_VMINDIST                      (1100052)   // Haze Vertical Min:
#define IDITG_HAZE_VMAXDIST                      (1100053)   // Haze Vertical Max:
#define IDITG_DELETE_ON_LOSE                     (1100054)   // Delete On Lose Content:
#define IDITG_DML_FILE_NAME                      (1100055)   // Material List DML:
#define IDITG_MAX_STR_LEN                        (1100056)   // Max Str Len:
#define IDITG_DISABLED_FONTNAME_TAG              (1100057)   // Disabled FontName Tag:
#define IDITG_BMA_FRAME_TIME                     (1100058)   // Time per frame:
#define IDITG_BMA_CONTINUOUS_PLAY                (1100059)   // Continuous Play?
#define IDITG_BMA_LOOP_WAIT_TIME                 (1100060)   // Time between loops
#define IDITG_HELP_TAG                           (1100061)   // Help Tag:
#define IDITG_SKY_ROTATION                       (1100200)   // Rotation (deg.):
#define IDITG_SKY_TEXTUREINDEX_1                 (1100201)   // Texture 1 Index:
#define IDITG_SKY_BACKGROUNDCOLOR                (1100218)   // Background Color: 
#define IDITG_SKY_AZIMUTH                        (1100220)   // Azimuth:
#define IDITG_SKY_INCIDENCE                      (1100221)   // Incidence:
#define IDITG_SKY_SHADOWS                        (1100222)   // Casts Shadows:
#define IDITG_SKY_LENSFLARE                      (1100223)   // Lens Flare:
#define IDITG_SKY_LIGHTINTENSITY                 (1100224)   // Directional Intensity (RGB):
#define IDITG_SKY_LIGHTAMBIENT                   (1100225)   // Ambient Intensity (RGB):
#define IDITG_SKY_BRIGHTSTAR                     (1100230)   // Bright Star Color (RGB):
#define IDITG_SKY_MEDIUMSTAR                     (1100231)   // Medium Star Color (RGB):
#define IDITG_SIZE                               (1100234)   // Size:
#define IDITG_DISTANCE                           (1100235)   // Distance:
#define IDITG_STARS_IN_FRONT                     (1100236)   // Stars render in front of textured sky:
#define IDITG_MIN_VALUE                          (1100334)   // Min Value:(float)
#define IDITG_MAX_VALUE                          (1100335)   // Max Value:(float)
#define IDITG_BUILD_LIGHTMAP                     (1100336)   // Recalculate Light Map
#define IDITG_SAVE_TERRAIN                       (1100337)   // Save As: Ted Vol
#define IDITG_POSITION                           (1100338)   // Position:
#define IDITG_ROTATION                           (1100339)   // Rotation:
#define IDITG_FILENAME                           (1100340)   // Filename:
#define IDITG_CONST_THUMB                        (1100343)   // Constant Sized Thumb:
#define IDITG_HORIZ_BAR                          (1100344)   // Horizontal Scrollbar:
#define IDITG_VERT_BAR                           (1100345)   // Vertical Scrollbar:
#define IDITG_SBAR_ALWAYS_ON                     (1100346)   // Always On
#define IDITG_SBAR_ALWAYS_OFF                    (1100347)   // Always Off
#define IDITG_SBAR_DYNAMIC                       (1100348)   // Dynamic
#define IDITG_CONSOLE_VAR                        (1100349)   // Console Variable:
#define IDITG_LINE_SPACING                       (1100350)   // Line Spacing:
#define IDITG_HORIZ_RESIZE_RIGHT                 (1100351)   // Resize Right
#define IDITG_HORIZ_RESIZE_WIDTH                 (1100352)   // Resize Width
#define IDITG_HORIZ_RESIZE_LEFT                  (1100353)   // Resize Left
#define IDITG_HORIZ_RESIZE_CENTER                (1100354)   // Resize Center
#define IDITG_VERT_RESIZE_BOTTOM                 (1100355)   // Resize Bottom
#define IDITG_VERT_RESIZE_HEIGHT                 (1100356)   // Resize Height
#define IDITG_VERT_RESIZE_TOP                    (1100357)   // Resize Top
#define IDITG_VERT_RESIZE_CENTER                 (1100358)   // Resize Center
#define IDITG_CONSOLE_CMD                        (1100359)   // Console Command:
#define IDITG_HEADER_SIZES                       (1100370)   // Header Dimensions:
#define IDITG_OPAQUE                             (1100371)   // Opaque?
#define IDITG_FILL_COLOR                         (1100372)   // Fill Color:
#define IDITG_BOARDER                            (1100373)   // Boarder?
#define IDITG_BOARDER_COLOR                      (1100374)   // Boarder Color:
#define IDITG_PC_RANGEHI                         (1100375)   // Range Upper Limit:
#define IDITG_PC_RANGELO                         (1100376)   // Range Lower Limit:
#define IDITG_PC_INCREMENT                       (1100377)   // Stepping Value:
#define IDITG_SELECT_FILL_COLOR                  (1100378)   // Select Fill Color:
#define IDITG_GHOST_FILL_COLOR                   (1100379)   // Disabled Fill Color:
#define IDITG_SELECT_BOARDER_COLOR               (1100380)   // Select Boarder Color:
#define IDITG_GHOST_BOARDER_COLOR                (1100381)   // Disabled Boarder Color:
#define IDITG_ALT_CONSOLE_CMD                    (1100382)   // Alt Console Command:
#define IDITG_TEXT_NUMBERS_ONLY                  (1100383)   // Numeric field only:
#define IDITG_HORIZ_RESIZE_RELATIVE              (1100384)   // Resize Relative
#define IDITG_VERT_RESIZE_RELATIVE               (1100385)   // Resize Relative
#define IDITG_MITR_COLLISIONFORWARD              (1101001)   // Collision Forward:
#define IDITG_MITR_AUTOFORWARD                   (1101002)   // Auto Forward:
#define IDITG_MITR_AUTOBACKWARD                  (1101003)   // Auto Backward:
#define IDITG_MITR_TIMESCALE                     (1101004)   // Time Scale:
#define IDITG_MITR_COLLISIONDELAY                (1101005)   // Collision Delay:
#define IDITG_MITR_FORWARDDELAY                  (1101006)   // Forward Delay:
#define IDITG_MITR_BACKWARDDELAY                 (1101007)   // Backward Delay:
#define IDITG_SIMLT_TYPE                         (1101100)   // Type:
#define IDITG_SIMLT_TYPE_POINT                   (1101101)   // Point
#define IDITG_SIMLT_TYPE_DIRECTIONAL             (1101102)   // Directional
#define IDITG_SIMLT_TYPE_WRAP                    (1101103)   // Wrap
#define IDITG_SIMLT_LOCATION                     (1101104)   // Location:
#define IDITG_SIMLT_DIRECTION                    (1101105)   // Direction:
#define IDITG_SIMLT_INTENSITY                    (1101106)   // Intensity:
#define IDITG_SIMLT_AMBIENTINTENSITY             (1101107)   // Ambient Intensity:
#define IDITG_SIMLT_RANGE                        (1101108)   // Range:
#define IDITG_SIMLT_STATICLIGHT                  (1101109)   // Static Light:

// ---- idjnm ----
#define IDJNM_CBX_CONNECTION_TYPES               (143601)   // connection types combo box
#define IDJNM_FSL_SERVER_SCROLL_LIST             (143602)   // fancy scroll list - server list
#define IDJNM_FLT_SERVER_LIST                    (143603)   // fancy list - server list
#define IDJNM_FSL_PHONE_SCROLL_LIST              (143604)   // fancy scroll list - phone list
#define IDJNM_FLT_PHONE_LIST                     (143605)   // fancy list - phone list
#define IDJNM_BTN_JOIN                           (143606)   // join button
#define IDJNM_BTN_ADD                            (143607)   // add button
#define IDJNM_BTN_DELETE                         (143608)   // delete button
#define IDJNM_BTN_EDIT                           (143609)   // edit button
#define IDJNM_BTN_MORE_INFO                      (143610)   // more info button
#define IDJNM_BTN_REFRESH_ALL                    (143612)   // more info button
#define IDJNM_BTN_FIND_NEW_SERVERS               (143613)   // more info button
#define IDJNM_FSL_PLAYER_SCROLL_LIST             (143614)   // fancy scroll list - phone list
#define IDJNM_FLT_PLAYER_LIST                    (143615)   // fancy list - phone list
#define IDJNM_MORE_INFO_TITLE_WIN                (143616)   // fancy list - phone list

// ---- idksc ----
#define IDKSC_EDT_MSG                            (144267)
#define IDKSC_BTN_OK                             (144268)

// ---- idlbx ----
#define IDLBX_DEMO_LIST                          (140006)   // demo rec movie list box

// ---- idmap ----
#define IDMAP_ACTION_GENERAL                     (500803)   // General
#define IDMAP_ACTION_VEHICLE                     (500800)   // Vehicle

// ---- idmmt ----
#define IDMMT_MAIN                               (142001)   // main menu
#define IDMMT_MP                                 (142002)   // multi-player
#define IDMMT_SP                                 (142003)   // single-player

// ---- idmnt ----
#define IDMNT_NANO_L                             (302464)   // Nano-repair Module

// ---- idmvi ----
#define IDMVI_MAP_VIEW                           (144531)
#define IDMVI_SCROLL_VIEW                        (144532)
#define IDMVI_STATUS_VIEW                        (144533)
#define IDMVI_BTN_ZOOM_IN                        (144534)
#define IDMVI_BTN_ZOOM_OUT                       (144535)
#define IDMVI_BTN_EXIT                           (144536)
#define IDMVI_MAP_FRAME                          (144537)
#define IDMVI_STATUS_FRAME                       (144538)
#define IDMVI_BTN_CENTER                         (144539)

// ---- idomw ----
#define IDOMW_SCANX_LIST                         (144701)
#define IDOMW_ENCY_LIST                          (144702)
#define IDOMW_SCANX_VIEW                         (144703)
#define IDOMW_ENCY_VIEW                          (144704)
#define IDOMW_ENCY_TEXT_FORMAT                   (144705)

// ---- idopt ----
#define IDOPT_TAB_GENERAL                        (143701)   // general tab
#define IDOPT_TAB_GRAPHICS                       (143702)   // graphics tab
#define IDOPT_PNL_GENERAL                        (143703)   // general panel
#define IDOPT_PNL_GRAPHICS                       (143704)   // graphics panel
#define IDOPT_PLT_GENERAL                        (143705)   // graphics panel
#define IDOPT_PLT_GRAPHICS                       (143706)   // graphics panel
#define IDOPT_CBX_INPUT_CONFIG                   (143709)   // input config
#define IDOPT_BTN_EDIT_CONFIG                    (143710)   // input config
#define IDOPT_BTN_NEW_CONFIG                     (143711)   // input config
#define IDOPT_BTN_YES_RECORD_PROMPT              (143712)   // prompt for recording
#define IDOPT_BTN_NO_RECORD_PROMPT               (143713)   // prompt for recording
#define IDOPT_EDT_RECORD_TIME_LIMIT              (143714)   // time limit for recording
#define IDOPT_TAB_CHAT                           (143717)   // chat tab
#define IDOPT_PNL_CHAT                           (143718)   // chat panel
#define IDOPT_CHT_EDT_NICKNAME                   (143720)
#define IDOPT_CHT_EDT_REALNAME                   (143721)
#define IDOPT_CHT_LST_SERVERS                    (143722)
#define IDOPT_CHT_BTN_ADD_SERVER                 (143723)
#define IDOPT_CHT_BTN_YES_AUTORECONNECT          (143724)
#define IDOPT_CHT_BTN_YES_DISCONNECT             (143726)
#define IDOPT_CHT_BTN_EDIT_SERVER                (143728)
#define IDOPT_CHT_BTN_DELETE_SERVER              (143729)
#define IDOPT_BTN_YES_VSYNC                      (143730)   // vsync on
#define IDOPT_BTN_NO_YSYNC                       (143731)   // vsync off

// ---- idpal ----
#define IDPAL_CYBRID_SCRAMBLE                    (180018)   // cybridScramble.ppl
#define IDPAL_HUMAN_SCRAMBLE                     (180019)   // humanScramble.ppl
#define IDPAL_PAL_DEFAULT                        (189998)   // darkpal.pal

// ---- idpba ----
#define IDPBA_SCROLL                             (170001)   // scroll.pba
#define IDPBA_LEAD                               (170003)   // lead.pba
#define IDPBA_RETICAL                            (170004)   // retical.pba
#define IDPBA_LEAD_LOW                           (170005)   // lead_low.pba
#define IDPBA_RETICAL_LOW                        (170006)   // retical_low.pba
#define IDPBA_COMBO_BOX                          (170007)   // comboBox.pba
#define IDPBA_BTN_CRNR                           (170008)   // btn_crnr.pba
#define IDPBA_TOGGLE_BTN                         (170009)   // toggleBtn.pba
#define IDPBA_TITLE_WIN                          (170010)   // titleWin.pba
#define IDPBA_EDIT                               (170011)   // textEdit.pba
#define IDPBA_HUD_SCROLL                         (170012)   // scrollHud.pba
#define IDPBA_HUD_SCROLL_LOW                     (170013)   // scrollHudLow.pba
#define IDPBA_PREVIEW_WIN                        (170014)   // previewWin.pba
#define IDPBA_SLIDER                             (170015)   // slider.pba
#define IDPBA_RADAR_LOW                          (170016)   // radar_low.pba
#define IDPBA_RADAR_HIGH                         (170017)   // radar_high.pba
#define IDPBA_HUD_SLIDER                         (170019)   // slider_hud.pba
#define IDPBA_HUD_TEXT_EDIT                      (170020)   // textEdit_hud.pba
#define IDPBA_HARDPOINT_ANIM                     (170022)   // hardPoint.pba
#define IDPBA_COMP_LIST_PANE                     (170023)   // compList.pba
#define IDPBA_TABS_SMALL                         (170024)   // tabSmall.pba
#define IDPBA_TABS_LARGE                         (170025)   // tabLarge.pba
#define IDPBA_CONNECTING_LEFT                    (170029)   // conLeft.pba
#define IDPBA_EIGHT_PACK_CRNR                    (170042)   // eightPackCrnr.pba
#define IDPBA_SCROLL_HUD                         (170045)   // scrollHud.pba
#define IDPBA_LOADING_LEFT                       (170053)   // loadLeft.pba
#define IDPBA_LOADING_RIGHT                      (170054)   // loadRight.pba
#define IDPBA_HS_BTN_EXIT                        (170064)   // but_hs_exit.pba
#define IDPBA_HS_BTN_START                       (170065)   // but_hs_start.pba
#define IDPBA_CS_BTN_EXIT                        (170066)   // but_cs_exit.pba
#define IDPBA_CS_BTN_START                       (170067)   // but_cs_start.pba
#define IDPBA_HCOMBO_BOX                         (170071)   // hcomboBox.pba
#define IDPBA_BOX_DEFAULT                        (179997)   // darkbox.pba
#define IDPBA_SCROLL_DEFAULT                     (179998)   // darkscroll.pba

// ---- idpic ----
#define IDPIC_CONTROLLER                         (141001)   // controller
#define IDPIC_PLAYER_NAME                        (141002)   // player name edit box
#define IDPIC_PLAYER_TEAM                        (141003)   // player team combo box
#define IDPIC_PLAYER_INPUT_CFG                   (141004)   // player input config combo box
#define IDPIC_PLAYER_SQUADNAME                   (141005)   // player squad name edit box

// ---- idpls ----
#define IDPLS_CTRL_BMP_HEAD                      (144401)
#define IDPLS_CTRL_TXT_NAME                      (144402)
#define IDPLS_CTRL_TXT_REP                       (144403)
#define IDPLS_CTRL_TXT_MISSIONS                  (144404)
#define IDPLS_CTRL_TXT_KILLS                     (144405)

// ---- idply ----
#define IDPLY_TOP_WIDSCREEN_BAND                 (140225)   // Top portion of the widescreen
#define IDPLY_BOTTOM_WIDSCREEN_BAND              (140226)   // Bottom portion of the widescreen

// ---- idpmd ----
#define IDPMD_TITLE_WIN                          (143801)   // title win
#define IDPMD_TEXT_WRAP                          (143802)   // title win
#define IDPMD_OK_BTN                             (143803)   // title win

// ---- idppf ----
#define IDPPF_CTRL_BTN_FACE                      (144102)
#define IDPPF_CTRL_BTN_LOGO                      (144103)
#define IDPPF_CTRL_CBX_CAMPAIGN                  (144104)
#define IDPPF_CTRL_EDIT_NAME                     (144105)
#define IDPPF_CTRL_EDIT_SQUAD                    (144106)
#define IDPPF_CTRL_BTN_DONE                      (144107)
#define IDPPF_CTRL_PACK_FACE                     (144109)
#define IDPPF_CTRL_PACK_LOGO                     (144110)
#define IDPPF_CTRL_SCROLL_FACE                   (144111)
#define IDPPF_CTRL_SCROLL_LOGO                   (144112)

// ---- idprc ----
#define IDPRC_CTRL_LIST_AVAILABLE                (144201)
#define IDPRC_MSG_PILOT_SELECTED                 (144202)
#define IDPRC_CTRL_BTN_RECRUIT                   (144203)
#define IDPRC_CTRL_PILOTSUMMARY                  (144205)
#define IDPRC_CTRL_TEXT_NOPILOTS                 (144206)

// ---- idprf ----
#define IDPRF_2D                                 (450001)

// ---- idpsc ----
#define IDPSC_CTRL_LBL_PERSONALITY               (144236)
#define IDPSC_CTRL_LBL_BIRTHPLANET               (144237)
#define IDPSC_CTRL_SCROLL                        (144238)
#define IDPSC_CTRL_LBL_REDACTOR                  (144239)
#define IDPSC_CTRL_WRP_REDACTOR                  (144240)
#define IDPSC_CTRL_LBL_BIRTHDATE                 (144241)
#define IDPSC_CTRL_WRP_BIRTHDATE                 (144242)
#define IDPSC_CTRL_LBL_OCCUPATION                (144245)
#define IDPSC_CTRL_TXT_OCCUPATION                (144246)
#define IDPSC_CTRL_WRP_BIRTHPLANET               (144247)
#define IDPSC_CTRL_LBL_BIO                       (144248)
#define IDPSC_CTRL_TXT_CALLSIGN                  (144250)
#define IDPSC_CTRL_ANIMATE_HEAD                  (144251)
#define IDPSC_CTRL_TEXT_NAME                     (144252)
#define IDPSC_CTRL_TEXT_REPUTATION               (144253)
#define IDPSC_CTRL_TEXT_PILOT                    (144254)
#define IDPSC_CTRL_TEXT_GUNNER                   (144255)
#define IDPSC_CTRL_TEXT_KILLS                    (144256)
#define IDPSC_CTRL_TEXT_DROPS                    (144257)
#define IDPSC_CTRL_TEXT_PERSONALITY              (144258)
#define IDPSC_CTRL_FORMAT_BIO                    (144259)

// ---- idrcc ----
#define IDRCC_EDT_FILENAME                       (144262)
#define IDRCC_BTN_OK                             (144263)
#define IDRCC_TXT_TIMEOUT                        (144264)

// ---- idsaa ----
#define IDSAA_COMPONENT_LIST                     (142299)
#define IDSAA_VEHICLE_LIST                       (143014)   // vehicle list active array
#define IDSAA_WEAPON_LIST                        (143015)   // weapon list active array
#define IDSAA_TEAM_LIST                          (143017)   // component list active array

// ---- idscb ----
#define IDSCB_EXIT                               (140228)   // scramble exit button
#define IDSCB_CONTROLLER                         (141901)   // controller

// ---- idscm ----
#define IDSCM_MOVIE_VIEW                         (144500)   // smk cinematic movie view

// ---- idsfx ----
#define IDSFX_HITVEHICLE                         (460503)
#define IDSFX_HITWALL                            (460504)
#define IDSFX_REACTOR_ON                         (460507)
#define IDSFX_REACTOR_OFF                        (460508)
#define IDSFX_ENEMY_SELECT                       (460509)
#define IDSFX_FRIENDLY_SELECT                    (460510)
#define IDSFX_COMPUTER_ON                        (460511)
#define IDSFX_NO_TARGET                          (460513)
#define IDSFX_SHIELD_CAP_NOTREADY                (460516)
#define IDSFX_SHIELD_CAP_BACKFIRE                (460517)
#define IDSFX_SHIELD_CAP_USE                     (460518)
#define IDSFX_REACTOR_CAP_NOTREADY               (460519)
#define IDSFX_REACTOR_CAP_BACKFIRE               (460520)
#define IDSFX_REACTOR_CAP_USE                    (460521)
#define IDSFX_SHIELD_ON                          (460522)
#define IDSFX_PILOT_HIT                          (460524)
#define IDSFX_SPOT_ON                            (460525)
#define IDSFX_SPOT_LOCK                          (460526)
#define IDSFX_ROCKET_BOOST_ON                    (460527)
#define IDSFX_ROCKET_BOOST_OFF                   (460528)
#define IDSFX_TURBINE_BOOST_ON                   (460529)
#define IDSFX_TURBINE_BOOST_OFF                  (460530)
#define IDSFX_ROLLOVER                           (461000)
#define IDSFX_SHELL_MUSIC                        (461003)
#define IDSFX_FOOTFALL_TERRAIN                   (461500)
#define IDSFX_FOOTFALL_ZED                       (461501)
#define IDSFX_NEW_MESSAGE                        (461512)

// ---- idsic ----
#define IDSIC_CONTROLLER                         (141701)   // controller
#define IDSIC_MISSION                            (141702)   // mission name
#define IDSIC_GAME_TYPE                          (141703)   // game type name
#define IDSIC_MAX_TECH_LEVEL                     (141704)   // game type name
#define IDSIC_MAX_COMBAT_VALUE_PER_PLAYER        (141705)   // game type name
#define IDSIC_MAX_COMBAT_VALUE_PER_TEAM          (141706)   // game type name
#define IDSIC_MAX_MASS_PER_PLAYER                (141707)   // game type name
#define IDSIC_MAX_MASS_PER_TEAM                  (141708)   // game type name
#define IDSIC_NUM_PLAYERS                        (141709)   // game type name
#define IDSIC_FRAG_LIMIT                         (141710)   // game type name
#define IDSIC_TIME_LIMIT                         (141711)   // game type name
#define IDSIC_SPAWN_LIMIT                        (141712)   // game type name
#define IDSIC_ALLOW_DROP                         (141713)   // game type name

// ---- idsimobj ----
#define IDSIMOBJ_SSP_DAMAGETONONE                (1050011)   // Forward Damage to None
#define IDSIMOBJ_SSP_DAMAGETOPARENT              (1050012)   // Forward Full Damage to Parent
#define IDSIMOBJ_SSP_DAMAGETOPARENTATTEN         (1050013)   // Forward Attenuated Damage to Parent
#define IDSIMOBJ_SSP_DESTDONOTHING               (1050021)   // Do Nothing
#define IDSIMOBJ_SSP_DESTAPPLYMAXDAMAGE          (1050022)   // Apply Max Damage
#define IDSIMOBJ_SSP_DESTAPPLYDAMAGEPOINTS       (1050023)   // Apply Specified Destruction Points

// ---- idslg ----
#define IDSLG_PNL_SAVE                           (144211)
#define IDSLG_PNL_LOAD                           (144212)
#define IDSLG_LST_FILES                          (144213)
#define IDSLG_EDT_FILENAME                       (144214)
#define IDSLG_BMP_HEAD                           (144215)
#define IDSLG_TXT_NAME                           (144216)
#define IDSLG_TXT_SQUAD                          (144217)
#define IDSLG_TXT_MISSION                        (144218)
#define IDSLG_BTN_LOAD                           (144219)
#define IDSLG_BTN_SAVE                           (144220)
#define IDSLG_BTN_DELETE                         (144221)
#define IDSLG_BTN_CANCEL                         (144222)
#define IDSLG_TXT_BANNER                         (144223)

// ---- idsmc ----
#define IDSMC_PLAYER_HEAD                        (144001)
#define IDSMC_SQUAD_MATE_1_HEAD                  (144002)
#define IDSMC_SQUAD_MATE_2_HEAD                  (144003)
#define IDSMC_SQUAD_MATE_3_HEAD                  (144004)
#define IDSMC_PLAYER_VEH                         (144005)
#define IDSMC_SQUAD_MATE_1_VEH                   (144006)
#define IDSMC_SQUAD_MATE_2_VEH                   (144007)
#define IDSMC_SQUAD_MATE_3_VEH                   (144008)
#define IDSMC_PLAYER_CONTROL                     (144009)
#define IDSMC_SQUAD_MATE_CONTROL                 (144010)
#define IDSMC_VEH_CONTROL                        (144011)
#define IDSMC_PLAYER_SUMMARY_MFD                 (144012)
#define IDSMC_SQUAD_MATE_SUMMARY_MFD             (144013)
#define IDSMC_VEH_SUMMARY_MFD                    (144017)
#define IDSMC_SQUAD_CONTROL                      (144019)
#define IDSMC_SQUAD_STATISTICS_MFD               (144020)
#define IDSMC_SQUAD_MIS_HISTORY_MFD              (144021)
#define IDSMC_BTN_SQM_EXCHANGE                   (144027)
#define IDSMC_BTN_SQ_STATISTICS                  (144028)
#define IDSMC_BTN_SQ_MISSION_HISTORY             (144029)
#define IDSMC_BTN_VEH_EXCHANGE                   (144033)
#define IDSMC_PILOT_VACANT_MFD                   (144034)
#define IDSMC_VEH_VACANT_MFD                     (144035)
#define IDSMC_BTN_VEH_DISCARD                    (144036)
#define IDSMC_WRP_PILOTSLOT_STATUS               (144037)
#define IDSMC_WRP_VEHICLESLOT_STATUS             (144038)
#define IDSMC_BTN_SQM_DISMISS                    (144039)

// ---- idsmh ----
#define IDSMH_BTN_SQUAD_LOGO                     (144476)
#define IDSMH_TXT_SQUAD_NAME                     (144477)
#define IDSMH_WRP_SQUAD_HIST                     (144478)

// ---- idsmk ----
#define IDSMK_DYNAMIX                            (372002)   // dynamix.smk
#define IDSMK_SCANX_CYBRID                       (372004)   // scannex_cybrid.smk
#define IDSMK_SCANX_REBEL                        (372005)   // scannex_rebel.smk
#define IDSMK_SCANX_TERRAN                       (372006)   // scannex_terran.smk
#define IDSMK_SCANX_ALLI                         (372007)   // scannex_alliance.smk
#define IDSMK_SCANX_INQU                         (372008)   // scannex_inquisitor.smk
#define IDSMK_SCANX_MACH                         (372009)   // scannex_machinator.smk
#define IDSMK_SCANX_MELAN                        (372010)   // scannex_melanie.smk
#define IDSMK_SCANX_NAVY                         (372011)   // scannex_navy.smk
#define IDSMK_SCANX_ORBIT                        (372012)   // scannex_orbit.smk
#define IDSMK_SCANX_VENUS                        (372013)   // scannex_venus.smk
#define IDSMK_SCANX_POLICE                       (372014)   // scannex_police.smk
#define IDSMK_SCANX_PROV                         (372015)   // scannex_pvorctr.smk
#define IDSMK_SCANX_DYSTOPIAN                    (372016)   // scannex_dys_sno.smk
#define IDSMK_SCANX_CARDINAL                     (372017)   // scannex_spear.smk
#define IDSMK_SCANX_CAANON                       (372018)   // scannex_caanon.smk
#define IDSMK_SCANX_HARABEC                      (372019)   // scannex_harabec.smk
#define IDSMK_CREDITS                            (372020)   // credits.smk
#define IDSMK_TUTORIAL0                          (372030)   // tutorial1.smk

// ---- idspb ----
#define IDSPB_CONTROLLER                         (143101)   // controller
#define IDSPB_BMP_VIEW                           (143102)   // bitmap view
#define IDSPB_SMK_VIEW                           (143103)   // smacker view
#define IDSPB_BRIEFING_SC_VIEW                   (143104)   // briefing txt scroll view
#define IDSPB_BRIEFING_VIEW                      (143105)   // briefing txt view
#define IDSPB_OBJ_LIST_SC_VIEW                   (143106)   // objective list scroll view
#define IDSPB_OBJ_ACTIVE_ARRAY                   (143107)   // objective list active array
#define IDSPB_CAMPAIGN                           (143108)
#define IDSPB_MISSION                            (143109)
#define IDSPB_PLANET                             (143110)
#define IDSPB_LOCATION                           (143111)
#define IDSPB_DATE                               (143112)
#define IDSPB_SHORT_DESC                         (143113)
#define IDSPB_DROP_POINT_BTN                     (143114)
#define IDSPB_OBJ_LIST_SC_PANE                   (143115)   // objective list scroll view
#define IDSPB_DROP_POINT_TXT                     (143116)
#define IDSPB_DROP_POINT_LIST                    (143117)

// ---- idspc ----
#define IDSPC_BTN_ENGAGE                         (143502)   // engage button
#define IDSPC_BTN_SQUAD                          (143503)   // squad button
#define IDSPC_PILOT_SUMMARY                      (143507)   // pilot summary control
#define IDSPC_VEHICLE_SUMMARY                    (143508)   // vehicle summary control
#define IDSPC_TEXT_SQUAD                         (143509)   // squad name control
#define IDSPC_WRAP_NAME                          (143510)   // player name control
#define IDSPC_TEXT_REP                           (143511)   // player rep control
#define IDSPC_FRMT_HELP                          (143512)   // player help format thingy
#define IDSPC_TEXT_TECH_CLEARANCE                (143514)   // tech clearance

// ---- idsps ----
#define IDSPS_CONTROLLER                         (143201)   // controller

// ---- idspt ----
#define IDSPT_PLAYER                             (143401)   // player tab
#define IDSPT_SQUAD                              (143402)   // squad tab
#define IDSPT_BRIEFING                           (143404)   // briefing tab

// ---- idspu ----
#define IDSPU_BITMAP                             (140229)   // Single player save alert popup bitmap ctrl

// ---- idsqs ----
#define IDSQS_BTN_SQUAD_LOGO                     (144451)
#define IDSQS_TXT_SQUAD_NAME                     (144452)
#define IDSQS_TXT_SQUAD_NAME1                    (144453)
#define IDSQS_TXT_SQUAD_KILLS1                   (144457)

// ---- idstr ----
#define IDSTR_ACCEPT                             (130010)   // Accept
#define IDSTR_OKAY                               (130012)   // OK
#define IDSTR_CANCEL                             (130013)   // Cancel
#define IDSTR_ERROR                              (130014)   // ERROR
#define IDSTR_START                              (130016)   // Start
#define IDSTR_SERVER_NAME                        (130023)   // Server NAME:
#define IDSTR_NUM_PLAYERS_ALLOW                  (130024)   // MAX PLAYERS:
#define IDSTR_CREATE_SERVER                      (130030)   // Create server
#define IDSTR_PASSWORD                           (130035)   // Password
#define IDSTR_SHIELDS                            (130040)   // SHIELDS:
#define IDSTR_ENERGY                             (130041)   // ENERGY:
#define IDSTR_PLAY                               (130043)   // PLAY
#define IDSTR_RADAR                              (130046)   // Radar:
#define IDSTR_AIM_RET                            (130047)   // Aim Sys:
#define IDSTR_WEAPON                             (130048)   // Weapon:
#define IDSTR_SELECT                             (130049)   // HUD selector
#define IDSTR_SHIELD                             (130050)   // Shields:
#define IDSTR_SELF_DAMAGE                        (130051)   // Status:
#define IDSTR_COLOR_SCHEME                       (130052)   // Cycle Colors
#define IDSTR_TARGET_DAMAGE                      (130053)   // Target:
#define IDSTR_STATUS                             (130054)   // Status
#define IDSTR_TARGET                             (130055)   // Target
#define IDSTR_YES                                (130056)   // YES
#define IDSTR_NO                                 (130057)   // NO
#define IDSTR_SCENARIO                           (130059)   // SCENARIO:
#define IDSTR_HOST_MENU                          (130062)   // HOST MENU
#define IDSTR_OPT_ON                             (130064)   // On
#define IDSTR_OPT_OFF                            (130065)   // Off
#define IDSTR_OPT_ROTATE                         (130066)   // Rotate Only
#define IDSTR_OPT_ANIMATE                        (130067)   // Animate Only
#define IDSTR_OPT_ROT_N_ANIM                     (130068)   // Rot and Anim
#define IDSTR_HUD_PREFS                          (130069)   // Hud Prefs
#define IDSTR_SIM_PREFS                          (130070)   // Sim Prefs
#define IDSTR_PREF_SCENERY_DETAIL                (130071)   // Scenery DETAIL:
#define IDSTR_PREF_VEHICLE_DETAIL                (130072)   // Vehicle DETAIL:
#define IDSTR_PREF_FX_DETAIL                     (130074)   // Special effects detail:
#define IDSTR_PREF_AUTO_DETAIL                   (130075)   // Auto detail aggressiveness:
#define IDSTR_PREVIEW                            (130080)   // Preview
#define IDSTR_NONE                               (130081)   // NONE
#define IDSTR_AVAILABLE                          (130082)   // Available
#define IDSTR_DELETE                             (130088)   // Delete
#define IDSTR_FRAG_LIMIT                         (130097)   // FRAG LIMIT:
#define IDSTR_TIME_LIMIT                         (130098)   // TIME limit (minutes):
#define IDSTR_GAME_TYPE                          (130099)   // GAME TYPE:
#define IDSTR_DEATH_MATCH                        (130100)   // Death Match
#define IDSTR_TEAM_PLAY                          (130101)   // Team Play
#define IDSTR_UDP_PORT_NUMBER                    (130103)   // TCP/IP PORT NUMBER:
#define IDSTR_MAIN_MENU                          (130106)   // MAIN MENU
#define IDSTR_TEAM_YELLOW                        (130118)   // Yellow Team
#define IDSTR_TEAM_RED                           (130119)   // Red Team
#define IDSTR_TEAM_BLUE                          (130120)   // Blue Team
#define IDSTR_TEAM_PURPLE                        (130121)   // Purple Team
#define IDSTR_L_NAME                             (130126)   // GAME server
#define IDSTR_L_PING                             (130127)   // PING
#define IDSTR_L_GAME_TYPE                        (130128)   // GAME TYPE
#define IDSTR_L_PLAYERS                          (130129)   // Players
#define IDSTR_GAME_INFO                          (130135)   // GAME INFO
#define IDSTR_L_PLAYER_NAME                      (130136)   // Player NAME
#define IDSTR_L_TEAM                             (130137)   // TEAM
#define IDSTR_L_VEHICLE                          (130138)   // Vehicle
#define IDSTR_INVALID_SERVER_PORT                (130139)   // Could not obtain the specifed Port for the server.  Please e
#define IDSTR_INVALID_MAX_PLAYER                 (130140)   // You must specify a number between 1 and %d for the Max Playe
#define IDSTR_INVALID_FRAG_LIMIT                 (130141)   // You must specify a positive number for the Frag Limit field 
#define IDSTR_INVALID_TIME_LIMIT                 (130142)   // You must specify a positive number less then or equal to 144
#define IDSTR_DIFFERENT_VERSION                  (130143)   // Incompatible versions.  The server is running version %s and
#define IDSTR_DEFUALT_PREFS_CREATED              (130144)   // %s %dMhz CPU was detected.\\nStarsiege has just been configur
#define IDSTR_INVALID_UDP_PORT_NUMBER            (130145)   // Please specify a number for the TCP/IP Port Number field
#define IDSTR_EDIT                               (130147)   // EDIT
#define IDSTR_UDP                                (130148)   // TCP/IP
#define IDSTR_SERIAL                             (130149)   // Direct Serial at COM%d:
#define IDSTR_MODEM                              (130151)   // Modem
#define IDSTR_IPX                                (130152)   // IPX
#define IDSTR_OPTIONS                            (130155)   // Options
#define IDSTR_EXIT_SIM                           (130156)   // Would you like to exit to the wait room?
#define IDSTR_EXIT_DEDICATED                     (130157)   // Are you sure you want to shut down this dedicated server?
#define IDSTR_SHUT_DOWN_SERVER                   (130159)   // Shut down server
#define IDSTR_INPUT_CONFIG                       (130161)   // Input configuration
#define IDSTR_SCORE_BOARD                        (130162)   // Score board
#define IDSTR_UNKNOWN                            (130167)   // unknown
#define IDSTR_INVALID_PLAYER_NAME                (130168)   // Please type in your name on the Player Info panel. (The panel with a head icon)
#define IDSTR_TELL_PLAYER                        (130169)   // Send a message to a specific PLAYER:
#define IDSTR_TELL_TARGET                        (130170)   // Send a message to your current TARGET:
#define IDSTR_TELL_TEAM                          (130171)   // Send a message to your TEAM:
#define IDSTR_TELL_ALL                           (130172)   // Send a message to EVERYONE:
#define IDSTR_WINDOWED_MODE                      (130173)   // Windowed MODE:
#define IDSTR_FULLSCREEN_MODE                    (130174)   // Full screen mode:
#define IDSTR_FULLSCREEN_RES                     (130176)   // Full screen resolution:
#define IDSTR_JOIN_GAME                          (130179)   // JOIN GAME
#define IDSTR_NEW_ADDRESS                        (130180)   // NEW address
#define IDSTR_EDIT_ADDRESS                       (130181)   // EDIT address
#define IDSTR_SEARCHING                          (130184)   // Searching.....
#define IDSTR_PORT                               (130188)   // PORT:
#define IDSTR_RADAR_ACTIVE                       (130189)   // Active
#define IDSTR_RADAR_PASSIVE                      (130190)   // Passive
#define IDSTR_L_CPU_SPEED                        (130195)   // CPU(MHZ)
#define IDSTR_OPT_TRACK                          (130199)   // Track Only
#define IDSTR_OPT_TRACK_N_ANIM                   (130200)   // Track and Anim
#define IDSTR_INVERT_REVERSE_TURN                (130201)   // Invert reverse turn:
#define IDSTR_REVERSE_TURN                       (130202)   // Reverse TURN:
#define IDSTR_CHAT_CENSOR                        (130203)   // Censor chat messages:
#define IDSTR_NO_CHAT_CENSOR                     (130204)
#define IDSTR_PACKET_RATE                        (130205)   // Packet RATE: (4-15)
#define IDSTR_OPT_SOLID                          (130206)   // With Backgnd 2
#define IDSTR_OPT_INNER_SOLID                    (130207)   // With Backgnd 1
#define IDSTR_CHAT_RECIEVE                       (130208)   // Mesgs:
#define IDSTR_V_ENGINE                           (130215)   // ENGINE:
#define IDSTR_V_REACTOR                          (130216)   // REACTOR:
#define IDSTR_V_SHIELDS                          (130217)   // SHIELDS:
#define IDSTR_V_SENSORS                          (130218)   // SENSORS:
#define IDSTR_V_MOUNT_1                          (130221)   // Mount 1:
#define IDSTR_V_SKIN                             (130231)   // SKIN:
#define IDSTR_COULD_NOT_SAVE_FILE                (130238)   // Could not save file... Write protected?
#define IDSTR_DEFAULT                            (130239)   // Default
#define IDSTR_COMP_TOTAL_MASS                    (130240)   // MASS:
#define IDSTR_COMP_TOTAL_COMBATVALUE             (130241)   // Combat VALUE:
#define IDSTR_COMP_MAX_TECH_LEVEL                (130242)   // TECH LEVEL:
#define IDSTR_ERR_EXCEED_MASS                    (130244)   // Exceeds mass limit
#define IDSTR_ERR_EXCEED_TECH                    (130245)   // Exceeds tech limit
#define IDSTR_ERR_EXCEED_COMBAT                  (130246)   // Exceeds combat value limit
#define IDSTR_ERR_EXCEED_HP                      (130247)   // Incompatible on this mount
#define IDSTR_CUST_VEH                           (130248)   // Custom
#define IDSTR_FACTORY_VEH                        (130249)   // Standard
#define IDSTR_READY                              (130251)   // Ready
#define IDSTR_NOT_READY                          (130252)   // NOT ready
#define IDSTR_LOADING                            (130253)   // Loading mission...
#define IDSTR_DROP_IN_PROGRESS                   (130254)   // Drop in progress:
#define IDSTR_OPT_COMBAT_VALUE_LIM               (130256)   // Combat value limit:
#define IDSTR_OPT_TECH_LEVEL_LIM                 (130257)   // Tech level limit:
#define IDSTR_OPT_MASS_LIM                       (130258)   // MASS LIMIT:
#define IDSTR_TAB_VEHICLE_LAB                    (130259)   // Vehicle
#define IDSTR_TAB_CHAT_ROOM                      (130261)   // CHAT
#define IDSTR_TAB_SCOREBOARD                     (130263)   // Score
#define IDSTR_TAB_SERVERINFO                     (130265)   // Server
#define IDSTR_TAB_PLAYERINFO                     (130267)   // Player
#define IDSTR_TAB_ADIM                           (130269)   // Admin
#define IDSTR_SERVER_NO_DROP_ERROR               (130270)   // This server does not allow drop-in progress.  You may only j
#define IDSTR_INVALID_TECH_LEVEL_LIMIT           (130271)   // Please specify a positive number less than or equal to 10 fo
#define IDSTR_INVALID_COMBAT_VALUE_LIMIT         (130272)   // Please specify a positive number for the Combat Value Limit 
#define IDSTR_INVALID_MASS_LIMIT                 (130273)   // Please specify a positive number for the Mass Limit field or
#define IDSTR_PREF_GAMMA                         (130274)   // GAMMA:
#define IDSTR_INVALID_NO_VEHICLE                 (130276)   // Please load a vehicle in the Vehicle Lab Panel. (The panel w
#define IDSTR_MULTIPLAYER                        (130282)   // Multiplayer
#define IDSTR_SINGLEPLAYER                       (130284)   // Single player
#define IDSTR_CHAT_ARRAY_ALL                     (130288)   // All
#define IDSTR_CHAT_ARRAY_YELLOW                  (130289)   // Yellow Team
#define IDSTR_LL_READY                           (130293)   // Ready
#define IDSTR_LL_PLAYER                          (130294)   // Player
#define IDSTR_LL_SQUAD                           (130295)   // Squad
#define IDSTR_LL_TEAM                            (130296)   // TEAM
#define IDSTR_LL_VEHICLE                         (130297)   // Vehicle
#define IDSTR_LL_TECH_LEVEL                      (130298)   // TECH level
#define IDSTR_LL_MASS                            (130299)   // MASS
#define IDSTR_LL_COMBAT_VALUE                    (130300)   // Combat value
#define IDSTR_SAVE_GAME                          (130318)   // SAVE GAME
#define IDSTR_LOAD_GAME                          (130319)   // LOAD GAME
#define IDSTR_V_ARMOR                            (130320)   // ARMOR:
#define IDSTR_V_PILOT                            (130321)   // PILOT:
#define IDSTR_V_COMPUTER                         (130322)   // COMPUTER:
#define IDSTR_V_CLOAK                            (130323)   // CLOAK:
#define IDSTR_V_ECM                              (130324)   // ECM:
#define IDSTR_V_THERMALDIFFUSER                  (130325)   // Thermal DIFFUSER:
#define IDSTR_V_LASERTARGETING                   (130327)   // Laser TARGETING:
#define IDSTR_V_NANOREPAIR                       (130328)   // NANO REPAIR:
#define IDSTR_V_SHIELDMODULATOR                  (130329)   // Shield MODULATOR:
#define IDSTR_V_EXTRABATTERY                     (130330)   // BATTERY:
#define IDSTR_V_CAPACITOR                        (130332)   // CAPACITOR:
#define IDSTR_V_TURBINEBOOST                     (130333)   // Turbine BOOST:
#define IDSTR_V_FIELDSTABLILIZER                 (130334)   // Field STABLILIZER:
#define IDSTR_V_ROCKETBOOSTER                    (130335)   // Rocket BOOSTER:
#define IDSTR_V_SHIELDAMPLIFIER                  (130336)   // Shield AMPLIFIER:
#define IDSTR_V_SHIELDCAPACITOR                  (130337)   // Shield CAPACITOR:
#define IDSTR_V_LIFESUPPORT                      (130338)   // LIFE SUPPORT:
#define IDSTR_V_ANTIGRAVGENERATOR                (130339)   // Antigrav GENERATOR:
#define IDSTR_V_ELECTROHULL                      (130340)   // ELECTROHULL:
#define IDSTR_V_AMMOPACK                         (130349)   // AMMO PACK:
#define IDSTR_V_SPECIAL                          (130350)   // Special %d:
#define IDSTR_ALL_AMMO_BASED                     (130355)   // All ammo based
#define IDSTR_ALL_ENERGY_BASED                   (130356)   // All energy based
#define IDSTR_ALL_TARGET_LOCKING                 (130357)   // All target locking
#define IDSTR_KILL_SERVER                        (130360)   // END GAME
#define IDSTR_DISCONNECT                         (130361)   // EXIT GAME
#define IDSTR_INVALID_TEAM_COMBAT_VALUE_LIMIT    (130365)   // Please specify a positive number for the Team Combat Value L
#define IDSTR_INVALID_TEAM_MASS_LIMIT            (130366)   // Please specify a positive number for the Team Mass Limit fie
#define IDSTR_SD_TEAM_COMBAT_VALUE               (130367)   // Team Combat Val:
#define IDSTR_SD_TEAM_MASS                       (130368)   // Team Mass:
#define IDSTR_INVALID_TEAM_VALUE                 (130369)   // Your team has exceeded either the Max Combat Value or Max Ma
#define IDSTR_ENTER_GAME                         (130372)   // JOIN GAME
#define IDSTR_ERR_EXCEED_TEAM_COMBAT             (130373)   // Exceeds team combat value limit
#define IDSTR_ERR_EXCEED_TEAM_MASS               (130374)   // Exceeds team mass limit
#define IDSTR_INVALID_BAD_VEHICLE                (130376)   // Bad Vehicle Error.  Your vehicle data specs are out of sync 
#define IDSTR_INVALID_SPAWN_LIMIT                (130377)   // You have reached the spawn limit.  You may not enter the gam
#define IDSTR_SPAWN_LIMIT_REACHED                (130378)   // Spawn limit reached.  Mission completed.
#define IDSTR_FRAG_LIMIT_REACHED                 (130379)   // Frag limit reached by %s with %d kills.  Mission completed.
#define IDSTR_SPAWN_LIMIT                        (130381)   // Spawn LIMIT:
#define IDSTR_ALL_HERCS                          (130382)   // ALL hercs
#define IDSTR_ALL_TANKS                          (130383)   // ALL tanks
#define IDSTR_ALL_CLEAR                          (130385)   // Clear
#define IDSTR_INVALID_NO_CONNECT_TYPE            (130387)   // No connection types selected.\\\\n \\\\n  You must select a conn
#define IDSTR_ACTIVATE_UDP_FAILED                (130388)   // Warning! \\\\n \\\\n Could not activate TCP/IP transport.  The p
#define IDSTR_ACTIVATE_IPX_FAILED                (130389)   // Warning! \\\\n \\\\n Could not activate IPX transport.
#define IDSTR_INVALID_IPX_PORT_NUMBER            (130392)   // You must specify a number for the IPX Port Number field
#define IDSTR_IPX_PORT                           (130393)   // Ipx port number:
#define IDSTR_LBL_IP                             (130394)   // IP:
#define IDSTR_LBL_NUMBER                         (130395)   // NUMBER:
#define IDSTR_LBL_IPX                            (130396)   // IPX:
#define IDSTR_PASSWORD_REQUIRED                  (130397)   // This server requires a password.\\n Please enter a password.
#define IDSTR_PASSWORD_PROMPT                    (130398)   // This server may require a password.\\\\n Please enter a passwo
#define IDSTR_MISSION_BRIEFING                   (130399)   // Mission briefing
#define IDSTR_TEAM_NEUTRAL                       (130403)   // Neutral
#define IDSTR_KILL_CUR_VEH                       (130404)   // Your vehicle is currently active in the game.  By entering the vehicle lab, you sacrifice your current vehicle and give the last person to hit you credit for the kill.\\n\\n  Do you wish to continue?
#define IDSTR_CN_ERR_CONNECT_TO_CLIENT           (130405)   // Cannot connect to a client.
#define IDSTR_CN_ERR_FAILED_VALIDATION           (130406)   // Could not validate as a Starsiege client.
#define IDSTR_CN_ERR_BAD_VERSION                 (130407)   // Client has different version than the server.  You can obtai
#define IDSTR_CN_ERR_SERVER_FULL                 (130408)   // The server is full
#define IDSTR_CN_ERR_BAD_NUM_VEHICLES            (130409)   // Client and server disagree on the number of vehicle chasses 
#define IDSTR_MISSION_OBJECTIVES                 (130410)   // Objectives
#define IDSTR_CAMPAIGN                           (130411)   // CAMPAIGN:
#define IDSTR_INVALID_NUM_TEAM_ALLOWED           (130417)   // You must have two or more teams for a team game.\\n\\n  Please
#define IDSTR_L_VERSION                          (130419)   // Version
#define IDSTR_L_MISSION                          (130420)   // Mission
#define IDSTR_L_ADDRESS                          (130423)   // Address
#define IDSTR_ST_DROP_IN_PROGRESS                (130424)   // Open - Drop in Progress
#define IDSTR_ST_SIMULTANEOUS_DROP_OPEN          (130425)   // Open - Simultaneous Drop
#define IDSTR_ST_SIMULTANEOUS_DROP_CLOSED        (130426)   // Closed - Simultaneous Drop
#define IDSTR_JNM_BEING_QUERIED                  (130428)   // Querying
#define IDSTR_JNM_TIMED_OUT                      (130429)   // Timed out
#define IDSTR_JNM_NUM_BEING_QUERIED              (130430)   // Querying SERVERS: %d remaining
#define IDSTR_L_PHONE_NUMBER                     (130431)   // Phone number
#define IDSTR_L_SAVE                             (130432)   // SAVE address
#define IDSTR_COMP_TD_TOP_SPEED                  (130433)   // Top Speed:
#define IDSTR_COMP_TD_ENERGY_DEMAND              (130434)   // Energy Demand:
#define IDSTR_NEWER_VER_OF_STARSIEGE             (130435)   // A newer version of Starsiege is available.\\n\\nYou can obtain
#define IDSTR_MASTER_MOTD                        (130436)   // Message of the day from %s: \\n\\n
#define IDSTR_WRONG_VERSION                      (130437)   // Version Incompatible
#define IDSTR_DEFAULT_UC                         (130443)   // Default
#define IDSTR_SOUND_SYSTEM                       (130444)   // Sound SYSTEM:
#define IDSTR_DIRECT_SOUND                       (130445)   // Direct sound
#define IDSTR_DIRECT_SOUND3D                     (130446)   // Direct sound 3D
#define IDSTR_DIRECT_AUREAL3D                    (130447)   // Aureal 3D
#define IDSTR_DIRECT_CREATIVE_LIVE3D             (130448)   // Creative labs live 3D
#define IDSTR_INVALID_NUM_VEHICLES_ALLOWED       (130450)   // One or more vehicles must be allowed in the game.\\n\\n  Pleas
#define IDSTR_RECRUIT_PILOT                      (130452)   // Recruit pilot
#define IDSTR_INTERNALS                          (130465)   // Internals:
#define IDSTR_MISSION_SUCCESSFUL                 (130470)   // Mission successful
#define IDSTR_MISSION_FAILED                     (130471)   // Mission failed
#define IDSTR_EXIT_SUCCESS                       (130477)   // Mission Successful.\\n\\nExit to Debriefing?
#define IDSTR_EXIT_FAIL                          (130478)   // \\nAbort Mission?
#define IDSTR_TIMER1                             (130486)   // Timer 1:
#define IDSTR_TIMER2                             (130487)   // Timer 2:
#define IDSTR_TIMER3                             (130488)   // Timer 3:
#define IDSTR_NA                                 (130490)   // N/A
#define IDSTR_ISSUE_ORDER                        (130494)   // Issue Command:
#define IDSTR_COMMAND                            (130496)   // Orders:
#define IDSTR_ISSUE_ORDER_TO                     (130497)   // Issue Order To:
#define IDSTR_HUD_OBJECTIVES                     (130498)   // Objectives
#define IDSTR_PRIMARY_OBJECTIVES                 (130499)   // Primary Objectives
#define IDSTR_SOFTWARE_TRANSLUCENCY              (130500)   // Software TRANSLUCENCY:
#define IDSTR_SOFTWARE_TRANSLUCENCY_OFF          (130501)
#define IDSTR_INTEL                              (130508)   // A compatible
#define IDSTR_NON_INTEL                          (130509)   // An Unknown
#define IDSTR_SECONDARY_OBJECTIVES               (130510)   // Secondary Objectives
#define IDSTR_OBJECTIVES                         (130511)   // Objectives
#define IDSTR_PRIMARY                            (130512)   // Primary
#define IDSTR_SECONDARY                          (130513)   // Secondary
#define IDSTR_DEBRIEFING                         (130514)   // Debriefing
#define IDSTR_NEW_TECHNOLOGY                     (130516)   // NEW technology
#define IDSTR_WEAPONS                            (130517)   // Weapons
#define IDSTR_COMPONENTS                         (130518)   // Components
#define IDSTR_VEHICLES                           (130519)   // Vehicles
#define IDSTR_GROUP                              (130375)   // Groups
#define IDSTR_CINEMATICS                         (130522)   // Cinematics
#define IDSTR_ADVANCED                           (130523)   // Advanced
#define IDSTR_CYBRID                             (130524)   // Cybrid
#define IDSTR_HUMAN                              (130525)   // Human
#define IDSTR_COMMON                             (130526)   // Common
#define IDSTR_SMALL                              (130528)   // Small
#define IDSTR_MEDIUM                             (130529)   // Medium
#define IDSTR_LARGE                              (130530)   // Large
#define IDSTR_XLARGE                             (130531)   // X-LARGE
#define IDSTR_INVALID_NO_MISSION                 (130534)   // Please select a mission first.
#define IDSTR_AL_ACTION                          (130539)   // Action
#define IDSTR_AL_DEVICE                          (130543)   // Device
#define IDSTR_AL_BINDING                         (130544)   // Binding
#define IDSTR_MISSING_REACTOR                    (130540)   // This vehicle is unpilotable because it does not have a react
#define IDSTR_MISSING_ENGINE                     (130541)   // This vehicle is unpilotable because it does not have an engi
#define IDSTR_MISSING_COMPUTER                   (130542)   // This vehicle is unpilotable because it does not have a compu
#define IDSTR_UNAVAILABLE_STRIPPED               (130545)   // Some of the components requested for this vehicle are not av
#define IDSTR_IC_DEVICE                          (130546)   // Device
#define IDSTR_IC_MOUSE                           (130547)   // Mouse
#define IDSTR_IC_KEYBOARD                        (130548)   // Keyboard
#define IDSTR_IC_JOYSTICK                        (130549)   // Joystick
#define IDSTR_SCANNING                           (130550)   // Scanning...
#define IDSTR_IC_POINTER                         (130551)   // Pointer
#define IDSTR_IC_MAKE                            (130552)   // Depress Value
#define IDSTR_IC_BREAK                           (130553)   // Release Value
#define IDSTR_IC_SQUARED                         (130555)   // Squared
#define IDSTR_IC_CUBED                           (130556)   // Cubed
#define IDSTR_IC_VALUE                           (130557)   // Value
#define IDSTR_IC_CENTERED                        (130558)   // Centered
#define IDSTR_IC_DEADZONE                        (130559)   // Deadzone
#define IDSTR_IC_FLIPPED                         (130560)   // Flipped
#define IDSTR_IC_KEY                             (130561)   // Key
#define IDSTR_IC_SCALE                           (130596)   // Scale
#define IDSTR_IC_AXIS                            (130562)   // Axis
#define IDSTR_IC_BUTTON                          (130563)   // Button
#define IDSTR_IC_POV                             (130564)   // Hat
#define IDSTR_IC_UP                              (130565)   // Up
#define IDSTR_IC_DOWN                            (130566)   // Down
#define IDSTR_IC_LEFT                            (130567)   // Left
#define IDSTR_IC_RIGHT                           (130568)   // Right
#define IDSTR_IC_ROT_AXIS                        (130569)   // Rot. Axis
#define IDSTR_IC_UNKNOWN                         (130570)   // Unknown
#define IDSTR_IC_SLIDER                          (130571)   // Slider
#define IDSTR_IC_WARN_CONFLICT                   (130590)   // WARNING: This input is already bound to the following action
#define IDSTR_IC_ASK_ACCEPT                      (130592)   // For the action \\ //
#define IDSTR_IC_ASK_MULT_ACTION                 (130593)   // The action \\ //
#define IDSTR_IC_ERR_MAKE_FIELD                  (130597)   // You must enter a number for the Depress Value edit field
#define IDSTR_IC_ERR_BREAK_FIELD                 (130598)   // You must enter a number for the Release Value edit field
#define IDSTR_IC_ERR_DEADZONE_FIELD              (130599)   // You must enter a number for the Dead Zone edit field
#define IDSTR_SCANNEX                            (130600)   // Scannex
#define IDSTR_ENCYCLOPEDIA                       (130601)   // WAR timeline
#define IDSTR_EXIT                               (130602)   // EXIT
#define IDSTR_SCANX_NEWSNET                      (130603)   // News Net
#define IDSTR_SCANX_MARS                         (130604)   // Mars Rebel
#define IDSTR_SCANX_CYBRID                       (130605)   // Cybrid
#define IDSTR_RACE_CYBRID                        (130607)   // Cybrid
#define IDSTR_OBJ_IGNORE                         (130608)   // Ignore
#define IDSTR_OBJ_ACTIVE                         (130609)   // Active
#define IDSTR_OBJ_COMPLETED                      (130610)   // Completed
#define IDSTR_OBJ_FAILED                         (130611)   // Failed
#define IDSTR_PLANET_DESERT                      (130617)   // Desert
#define IDSTR_PLANET_EUROPA                      (130618)   // Europa
#define IDSTR_PLANET_ICE                         (130619)   // Ice
#define IDSTR_PLANET_MARS                        (130620)   // Mars
#define IDSTR_PLANET_MERCURY                     (130621)   // Mercury
#define IDSTR_PLANET_MOON                        (130622)   // Moon
#define IDSTR_PLANET_PLUTO                       (130623)   // Pluto
#define IDSTR_PLANET_TEMPERATE                   (130624)   // Temperate
#define IDSTR_PLANET_TITAN                       (130625)   // Titan
#define IDSTR_PLANET_VENUS                       (130626)   // Venus
#define IDSTR_ERROR_NAME_REQUIRED                (130627)   // Please provide a player name.
#define IDSTR_ERROR_SQUAD_REQUIRED               (130628)   // Please provide a squad name.
#define IDSTR_ERROR_FACE_REQUIRED                (130629)   // Please choose a face for your player.
#define IDSTR_ERROR_LOGO_REQUIRED                (130630)   // Please choose a squad logo.
#define IDSTR_ERROR_CAMPAIGN_REQUIRED            (130631)   // You must choose a campaign.
#define IDSTR_ERROR_CAMPAIGN_INVALID             (130632)   // Unable to load specified campaign\\nCampaign may be invalid
#define IDSTR_TAB_GAME_INFO                      (130633)   // Game Info
#define IDSTR_WARN_CFG_CHANGE                    (130635)   // You will lose any unsaved changes.  Are you sure you want to
#define IDSTR_IC_WARN_CONFLICT_END               (130636)   // \\nIf you choose to continue, these actions will be OVER-WRIT
#define IDSTR_KEYMAP_SAVE_FAIL                   (130638)   // Could not be save keymap.\\nWrite Protected?
#define IDSTR_KEYMAP_SAVE_CONFIRM                (130639)   // \\n\\nA keymap of the same name already exists.\\nDo you to ove
#define IDSTR_KEYMAP_SAVE_BAD_NAME               (130640)   // A filename must be specified
#define IDSTR_IC_ERR_SCALE_FIELD                 (130641)   // You must enter a number for the Scale edit field
#define IDSTR_ERR_INVALID_FILENAME               (130642)   // File names cannot contain any of the following characters:\\n
#define IDSTR_MENU_RECORDINGS                    (130644)   // Recordings
#define IDSTR_VACANT_PILOT                       (130646)   // No squadmate assigned.  Click on the \\ //
#define IDSTR_VACANT_VEHICLE                     (130647)   // No vehicle assigned.  Click on the \\ //
#define IDSTR_SCAN_OUT_OF_RANGE                  (130649)   // Scanning...target out of range
#define IDSTR_SCAN_BEHIND                        (130650)   // Scanning...target behind
#define IDSTR_HLP_MAP_COMMAND_SELF               (130653)   // <JC>click to initiate nav marker assignment
#define IDSTR_HLP_MAP_DROP_NAV_MARKER            (130655)   // <JC>click to set your nav marker
#define IDSTR_HLP_MAP_GOTO                       (130656)   // <JC>click to send squadmate to desired position
#define IDSTR_HLP_MAP_JOIN_FORMATION             (130657)   // <JC>click to join formation
#define IDSTR_HLP_MAP_DEFEND                     (130658)   // <JC>click to send squadmate to defend this target
#define IDSTR_HLP_MAP_ATTACK                     (130659)   // <JC>click to send squadmate to attack this target
#define IDSTR_HLP_MAP_CLICK_ON_SELF              (130660)   // <JC>you can click on your vehicle'S icon to set your nav mar
#define IDSTR_HLP_MAP_CANNOT_SELECT              (130661)   // <JC>cannot order this item
#define IDSTR_HLP_MAP_COMMAND_SQUADMATE          (130662)   // <JC>click to order this squadmate
#define IDSTR_HLP_MAP_CLICK_ON_SQUAD             (130667)   // <JC>you can click on your squadmates to issue orders
#define IDSTR_HLP_MAP_PRESS_DELETE               (130668)   // <JC>you can cancel an order by pressing the delete key
#define IDSTR_HLP_MAP_RIGHT_MOUSE_BTN            (130669)   // <JC>you can quickly pan across the map by dragging the mouse
#define IDSTR_SAVE_CAMPAIGN_SCREEN               (130671)   // Save campaign screen
#define IDSTR_LOAD_CAMPAIGN_SCREEN               (130672)   // Load campaign screen
#define IDSTR_ERROR_NO_MESSAGE                   (130675)   // Please enter a broadcast message, or click \\ //
#define IDSTR_FORCE_DEBRIEF_FAIL                 (130676)   // \\nMission Failed
#define IDSTR_FORCE_DEBRIEF_SUCCESS              (130677)   // \\nMission Successful
#define IDSTR_TRAINEE                            (130681)   // Trainee
#define IDSTR_NO_PILOT_AVAILABLE                 (130682)   // There are no pilots available for this slot
#define IDSTR_NO_VEHICLE_AVAILABLE               (130683)   // There are no vehicles available for this slot
#define IDSTR_DROP_POINTS                        (130684)   // Select a Mission Entry Point:
#define IDSTR_LIST_PRIMARY_OBJS                  (130685)   // Primary Objectives:
#define IDSTR_LIST_SECONDARY_OBJS                (130686)   // Secondary Objectives:
#define IDSTR_ERR_PACKET_RATE                    (130688)   // Please enter a number between 4 and 15 for the Packet Rate
#define IDSTR_ERR_RECORD_TIME_OUT                (130689)   // Please enter 0 or a positive number for the time limit
#define IDSTR_ERR_NO_FILENAME                    (130690)   // No filename specified
#define IDSTR_BATTLE_RECORD_TIME_LIMIT           (130691)   // (Battle will be recorded for %d minutes)
#define IDSTR_BATTLE_RECORD_ENTIRETY             (130692)   // (The entire battle will be recorded)
#define IDSTR_GAME_SAVE_EMPTY                    (130701)   // A filename must be specified
#define IDSTR_GAME_LOAD_FAILURE                  (130704)   // Failure--Game could not be loaded.
#define IDSTR_GAME_CONFIRM_DELETE                (130705)   // Do you really want to delete this saved game?
#define IDSTR_GAME_COMFIRM_SAVE                  (130706)   // Do you really want to overwrite this saved game?
#define IDSTR_SP_ERROR_VEH                       (130708)   // All pilots must be assigned a vehicle.  Click on the helmet 
#define IDSTR_KICK                               (130712)   // KICK
#define IDSTR_BAN                                (130713)   // BAN
#define IDSTR_QUERY_KICK                         (130714)   // KICK \"%s\" from this server?  Please inform \"%s\" with a reason for kicking him/HER
#define IDSTR_QUERY_BAN                          (130715)   // BAN \"%s\" from this server for 20 minutes?  Please inform \"%s\" with a reason for banning him/HER.
#define IDSTR_REASON                             (130716)   // REASON:
#define IDSTR_IC_ASK_EDIT_ACCEPT                 (130717)   // The action \\ //
#define IDSTR_ENTER_AWAY_MESSAGE                 (130719)   // Enter an away message
#define IDSTR_ADVANCEMENTS                       (130720)   // Advancements
#define IDSTR_REP_ADVANCEMENT                    (130721)   // %s is now ranked as %s
#define IDSTR_TECH_ADVANCEMENT                   (130722)   // You are now qualified to operate level %d technology items
#define IDSTR_CASUALTIES                         (130723)   // Casualties / LOST equipment
#define IDSTR_PILOTS                             (130724)   // Pilots
#define IDSTR_DAMAGE                             (130725)   // Damage
#define IDSTR_ENEMIES_DESTROYED                  (130726)   // Enemies destroyed
#define IDSTR_FRIENDLIES_DESTROYED               (130731)   // Friendlies destroyed
#define IDSTR_TECHNOLOGY                         (130732)   // Technology
#define IDSTR_RANK                               (130733)   // RANK
#define IDSTR_ERR_ENTER_SERVER                   (130743)   // You must enter a server
#define IDSTR_AWAY_FROM_KEYBOARD                 (130746)   // Away from Keyboard ...
#define IDSTR_QUERY_RETURN                       (130747)   // You are currently marked as away. Would you like to return?
#define IDSTR_REP_NOVICE                         (130750)   // Novice
#define IDSTR_REP_GREEN                          (130751)   // Green
#define IDSTR_REP_REGULAR                        (130752)   // Regular
#define IDSTR_REP_VETERAN                        (130753)   // Veteran
#define IDSTR_REP_ELITE                          (130754)   // Elite
#define IDSTR_REP_SUPER_ELITE                    (130755)   // Super Elite
#define IDSTR_REP_LEGENDARY                      (130756)   // Legendary
#define IDSTR_HLP_MAP_PRESS_ESCAPE               (130758)   // <JC>you can exit the map view by pressing the escape key
#define IDSTR_HLP_NUMPAD_HOTKEY                  (130759)   // <JC>use the plus, minus, and digit keys on the numpad to zoo
#define IDSTR_SKILL_POOR                         (130760)   // Poor
#define IDSTR_SKILL_FAIR                         (130761)   // Fair
#define IDSTR_SKILL_AVERAGE                      (130762)   // Average
#define IDSTR_SKILL_GOOD                         (130763)   // Good
#define IDSTR_SKILL_EXCELLENT                    (130764)   // Excellent
#define IDSTR_SKILL_ACE                          (130765)   // Ace
#define IDSTR_ERR_NO_AXIS_INPUT                  (130768)   // You can not bind an axis for this action
#define IDSTR_CONFIRM_DELETE_VEH                 (130769)   // Do you really want to delete this vehicle file?
#define IDSTR_IC_WARN_CONFLICT_MID               (130776)   // '%s' in '%s'\\n
#define IDSTR_USE_VSYNC                          (130777)   // Sync with monitor refresh:
#define IDSTR_OPT_BACKGROUND                     (130778)   // With Background
#define IDSTR_COMP_TD_TOP_ACCER                  (130779)   // Top Acceleration
#define IDSTR_OFFLINE                            (130780)   // Offline
#define IDSTR_STRUCTURE                          130781   // Structure
#define IDSTR_TURRET                             130782   // Turret
#define IDSTR_MORE                               (130783)   // More
#define IDSTR_SP_ERROR_PILOT                     (130786)   // All vehicles must have a pilot.  Click on the helmet icon (b
#define IDSTR_SCANX_POLICE                       (130787)   // Police
#define IDSTR_TUTORIAL                           (130788)   // Tutorial
#define IDSTR_EXCHANGE_PILOT                     (130789)   // Exchange pilot
#define IDSTR_ALLOW_MIXED_TECH                   (130790)   // Allow tech mixing:
#define IDSTR_CD_AUDIO_VOLUME                    (130793)   // Cd audio volume:
#define IDSTR_CD_AUDIO_ON                        (130794)   // Cd audio on:
#define IDSTR_CD_AUDIO_OFF                       (130795)   // Cd audio off:
#define IDSTR_TECH_UNAVAIL_STRIPPED              (130796)   // This server restricts the mismatching of technology.\\n\\nThe 
#define IDSTR_IGNORE_CONNECT                     (130797)   // ignoring connection accept from \\ //
#define IDSTR_IGNORE_REJECT                      (130798)   // ignoring rejection from \\ //
#define IDSTR_IGNORE_CONNECT_DROP                (130799)   // ignoring connection drop from \\ //
#define IDSTR_WARN_VEH_UNSAVED                   (130824)   // \\nTHERE are unsaved changes to your vehicle.\\n\\nDO YOU still
#define IDSTR_INPUT_CONFIG_COLON                 (130827)   // Input CONFIGURATION:
#define IDSTR_BOTH_IPX_UDP                       (130828)   // Both TCP/IP and IPX
#define IDSTR_CONNECTION_LOST                    (130829)   // Connection Lost.
#define IDSTR_CANNOT_CONNECT_TIME                (130830)   // Connect request to %s timed out.\\n
#define IDSTR_NO_NAME                            (130831)   // no name
#define IDSTR_SENDING_PLAYERS                    (130832)   // Sending %d players
#define IDSTR_KICKED_MESG                        (130833)   // You were kicked from the game.  The Server Admin gave the fo
#define IDSTR_NONE_GIVEN                         (130834)   // none given
#define IDSTR_NOT_SERVER                         (130835)   // Not Server
#define IDSTR_BANNED_MSG                         (130836)   // You were banned from the game for %d minutes.  The Server Ad
#define IDSTR_SESSION_OPEN                       (130837)   // Session (%s): transport %s on port %d: %s
#define IDSTR_LWRCASE_SERVER                     (130838)   // server
#define IDSTR_LWRCASE_CLIENT                     (130839)   // client
#define IDSTR_MASTER_SERVER_NOT_RESPOND          (130841)   // Master server %d [%s] not responding
#define IDSTR_POLLING_MASTER                     (130842)   // Polling master server %d [%s]
#define IDSTR_END_MASTER_LIST                    (130843)   // End of master server list
#define IDSTR_NEXT                               (130847)   // NEXT
#define IDSTR_PREV                               (130848)   // PREV
#define IDSTR_FACTORY_VEH_ONLY                   (130849)   // Factory vehicles only:
#define IDSTR_CN_ERR_BAD_NUM_WEAPONS             (130850)   // Client and server disagree on the number of weapons availabl
#define IDSTR_CN_ERR_BAD_NUM_COMPONENTS          (130851)   // Client and server disagree on the number of components avail
#define IDSTR_COMP_WEAPON_UNAVAIL_STRIPPED       (130852)   // This server restricts the use of certain components and weap
#define IDSTR_SPECIAL                            (130854)   // SPECIAL:
#define IDSTR_INVALID_NUM_WEAPONS_ALLOWED        (130855)   // One or more weapons must be allowed in the game.\\n\\n  Please
#define IDSTR_INVALID_NUM_REACTORS_ALLOWED       (130856)   // One or more reactors must be allowed in the game.\\n\\n  Pleas
#define IDSTR_INVALID_NUM_ENGINES_ALLOWED        (130857)   // One or more engines must be allowed in the game.\\n\\n  Please
#define IDSTR_INVALID_NUM_COMPUTERS_ALLOWED      (130858)   // One or more computers must be allowed in the game.\\n\\n  Plea
#define IDSTR_2D_AUDIO_VOLUME                    (130859)   // 2D audio VOLUME:
#define IDSTR_3D_AUDIO_VOLUME                    (130860)   // 3D audio VOLUME:
#define IDSTR_SCANX_CAANON                       (130861)   // Caanon
#define IDSTR_SCANX_HARABEC                      (130862)   // Harabec
#define IDSTR_SHELL_MUSIC_ON                     (130863)   // Shell music on:
#define IDSTR_SHELL_MUSIC_OFF                    (130864)
#define IDSTR_SCAN_COMPUTER_DAMAGED              (130865)   // Scanning...computer damaged
#define IDSTR_MUTE_CHAT_FLOODING                 (130866)   // <F6>You will be muted for %d secs for flooding the chat syst
#define IDSTR_TECH_STRIPPED                      (130867)   // This server restricts components and weapons based on their 
#define IDSTR_SCANNING_REQUIRES_TARGET           (130868)   // Scanning requires a target
#define IDSTR_LTADS_REQUIRES_TARGET              (130869)   // Ltads designation requires a target
#define IDSTR_PLANET_EARTH                       (130870)   // Earth
#define IDSTR_YELLOW_TURRET                      130871   // Yellow Turret
#define IDSTR_RED_TURRET                         130872   // Red Turret
#define IDSTR_BLUE_TURRET                        130873   // Blue Turret
#define IDSTR_PURPLE_TURRET                      130874   // Purple Turret
#define IDSTR_8BIT_REQUIRED                      (130875)   // Starsiege runs best when your monitor color depth is set to 
#define IDSTR_VEHI_TABLE_HEADING                 (130876)   // <f2>Vehicle<L40>Tech Base<L61>Tech Level<L83>Available<L0>\\n
#define IDSTR_WEAP_TABLE_HEADING                 (130877)   // <f2>Weapon<L40>Tech Base<L61>Tech Level<L83>Available<L0>\\n<
#define IDSTR_REAC_TABLE_HEADING                 (130878)   // <f2>Reactor<L40>Tech Base<L61>Tech Level<L83>Available<L0>\\n
#define IDSTR_ENGI_TABLE_HEADING                 (130879)   // <f2>Engine<L40>Tech Base<L61>Tech Level<L83>Available<L0>\\n<
#define IDSTR_COMP_TABLE_HEADING                 (130880)   // <f2>Computer<L40>Tech Base<L61>Tech Level<L83>Available<L0>\\ //
#define IDSTR_ARMO_TABLE_HEADING                 (130881)   // <f2>Armor<L40>Tech Base<L61>Tech Level<L83>Available<L0>\\n<f
#define IDSTR_SHIE_TABLE_HEADING                 (130882)   // <f2>Shield<L40>Tech Base<L61>Tech Level<L83>Available<L0>\\n<
#define IDSTR_SENS_TABLE_HEADING                 (130883)   // <f2>Sensor<L40>Tech Base<L61>Tech Level<L83>Available<L0>\\n<
#define IDSTR_SPEC_TABLE_HEADING                 (130884)   // <f2>Special<L40>Tech Base<L61>Tech Level<L83>Available<L0>\\n
#define IDSTR_LWR_CYBRID                         (130885)   // Cybrid
#define IDSTR_LWR_HUMAN                          (130886)   // Human
#define IDSTR_LWR_COMMON                         (130887)   // Common
#define IDSTR_LWR_ALIEN                          (130888)   // Alien
#define IDSTR_LWR_YES                            (130889)   // Yes
#define IDSTR_LWR_NO                             (130890)   // No
#define IDSTR_LOW_DISK_SPACE_WARNING             (130891)   // Free disk space is running extremely low.  Starsiege may not
#define IDSTR_INVALID_SPAWN_LIMIT_INPUT          (130892)   // You must specify a positive number for the Spawn Limit field
#define IDSTR_CANNOT_CREATE_DIR                  (130893)   // Unable to create directory \\ //
#define IDSTR_CANNOT_SAVE_FILE                   (130894)   // Unable to save file \\ //
#define IDSTR_INVALID_COMBAT_LESS_THEN_PLAYER    (130896)   // The combat value limit for a team must be greater or equal t
#define IDSTR_INVALID_MASS_LESS_THEN_PLAYER      (130897)   // The mass limit for a team must be greater or equal to the ma
#define IDSTR_3D_HARDWARE_TYPE                   (130898)   // 3D hardware TYPE:
#define IDSTR_3D_OTHER                           (130899)   // Other
#define IDSTR_SCANX_ALLI                         (131000)   // Alliance
#define IDSTR_SCANX_INQU                         (131001)   // Inquisitor Sect
#define IDSTR_SCANX_MACH                         (131002)   // Machinator Sect
#define IDSTR_SCANX_MELAN                        (131003)   // Melanie
#define IDSTR_SCANX_NAVY                         (131004)   // Imperial Navy
#define IDSTR_SCANX_ORBIT                        (131005)   // Orbital Guard
#define IDSTR_SCANX_VENUS                        (131006)   // Venus Rebel
#define IDSTR_SCANX_PROVOCATEURS                 (131007)   // Provocateur Sect
#define IDSTR_SCANX_DYSTOPIAN                    (131008)   // Dystopian Sno-men
#define IDSTR_SCANX_CARDINAL                     (131009)   // Cardinal Spear
#define IDSTR_BOOTDATE                           (131040)   // Bootdate
#define IDSTR_BIRTHDATE                          (131041)   // Birthdate
#define IDSTR_AFFILIATION                        (131043)   // Affiliation
#define IDSTR_DEFAULT_AWAY_MSG                   (131049)   // Playing Starsiege
#define IDSTR_ERR_SELECT_CHANNEL                 (131050)   // Select or enter a channel name, or press cancel
#define IDSTR_ERR_ENTER_NAME                     (131051)   // Enter your nick name and real name, or press cancel
#define IDSTR_ERR_WHISPER_PARAMS                 (131052)   // Select someone other than yourself and type some text before
#define IDSTR_ERR_ACTION_PARAMS                  (131053)   // You must enter an action to send
#define IDSTR_ERR_ENTER_AWAY_MSG                 (131054)   // You must enter an away message
#define IDSTR_OBJ_INCOMPLETE                     (131056)   // Incomplete
#define IDSTR_IRC_INVITED                        (131057)   // %s has invited you to join room %s
#define IDSTR_IGNORE_USER                        (131059)   // Ignore User
#define IDSTR_KICK_USER                          (131062)   // Kick User ...
#define IDSTR_BAN_UNBAN_USER                     (131063)   // Ban / UnBan User ...
#define IDSTR_OPERATOR                           (131064)   // Operator
#define IDSTR_SPEAKER                            (131065)   // Speaker
#define IDSTR_SPECTATOR                          (131066)   // Spectator
#define IDSTR_LEAVE_ROOM                         (131068)   // Leave Room
#define IDSTR_PROPERTIES                         (131069)   // Properties ...
#define IDSTR_KICK_REASON                        (131070)   // Please enter your reason for kicking %s
#define IDSTR_PEOPLE_BANNED                      (131071)   // People banned from %s
#define IDSTR_CHANPROPS_OPER_BANNER              (131084)   // As a channel operator, you can set the following properties
#define IDSTR_CHANPROPS_SPKR_BANNER              (131085)   // As a channel speaker, you can only set the channel topic
#define IDSTR_CHANPROPS_SPEC_BANNER              (131086)   // As a channel spectator, you can only set the channel topic
#define IDSTR_CHANPROPS_NOT_OPER_BANNER          (131087)   // You are not a channel operator, and cannot set any properties
#define IDSTR_DEFAULT_IRC_SERVER                 (131095)   // irc.dynamix.com
#define IDSTR_DEFAULT_IRC_PORT                   (131096)   // 6667
#define IDSTR_NAME_NO_COLON                      (131099)   // NAME
#define IDSTR_TOPIC                              (131100)   // Topic
#define IDSTR_PRIVATE_CHAT                       (131102)   // Private Chat
#define IDSTR_PING_USER                          (131103)   // Ping User
#define IDSTR_WHO_IS_THIS                        (131104)   // Who is This
#define IDSTR_INVITE_USER                        (131107)   // Invite User ...
#define IDSTR_REINFORCEMENTS                     (131108)   // Reinforcements
#define IDSTR_FIELD_SALVAGE                      (131109)   // Field salvage
#define IDSTR_TARGETED_BY                        (131110)   // You have been targeted by %s
#define IDSTR_UNTARGETED_BY                      (131111)   // %s dropped you as a target
#define IDSTR_MISSILE_LOCK_BY                    (131112)   // %s has missile lock
#define IDSTR_INCOMING_BY                        (131113)   // Incoming from %s
#define IDSTR_TARGETED                           (131114)   // You have been targeted
#define IDSTR_UNTARGETED                         (131115)   // You have been dropped as a target
#define IDSTR_MISSILE_LOCK                       (131116)   // Missile lock
#define IDSTR_INCOMING                           (131117)   // Incoming
#define IDSTR_ORBITCAM_YOU                       (131119)   // You
#define IDSTR_ORBITCAM_VEHICLE_COLON             (131120)   // Vehicle:
#define IDSTR_ORBITCAM_VEHICLE_NOCOLON           (131121)   // Vehicle
#define IDSTR_ORBITCAM_CONTROL                   (131122)   // Control:
#define IDSTR_ORBITCAM_CAMERA                    (131123)   // Camera
#define IDSTR_ORBITCAM_DEAD                      (131124)   // Dead
#define IDSTR_ORBITCAM_KILLED_BY                 (131125)   // Killed By
#define IDSTR_CHAT_DESTINATION                   (131129)   // Please select a destination for your message
#define IDSTR_SERVER_LIST_FULL                   (131130)   // Server list is full
#define IDSTR_CONNECTION_REJECTED                (131131)   // Connection rejected. %s.
#define IDSTR_CAMERA_PATH_REP                    (131132)   // This group already has a Camera Path Rep
#define IDSTR_NO_CFG_FILES_IN_KEYMAPS            (131133)   // There are no .cfg files in the keyMaps directory.
#define IDSTR_NAV                                (131134)   // nav
#define IDSTR_TITLE_REACTOR                      (131135)   // Reactor
#define IDSTR_TITLE_SENSORS                      (131136)   // Sensors
#define IDSTR_TITLE_SHIELD                       (131137)   // Shield
#define IDSTR_TITLE_ENGINE                       (131138)   // Engine
#define IDSTR_TITLE_ARMOR                        (131139)   // Armor
#define IDSTR_TITLE_COMPUTER                     (131140)   // Computer
#define IDSTR_TITLE_CLOAK                        (131141)   // Cloak
#define IDSTR_TITLE_ECM                          (131142)   // ECM
#define IDSTR_TITLE_THERMAL_DIFFUSER             (131143)   // Thermal Diffuser
#define IDSTR_TITLE_LASER_TARGETING              (131144)   // Laser Targeting Module
#define IDSTR_TITLE_NANO_REPAIR                  (131145)   // Nano-Repair Module
#define IDSTR_TITLE_SHIELD_MODULATOR             (131146)   // Shield Modulator
#define IDSTR_TITLE_EXTRA_BATTERY                (131147)   // Extra Battery
#define IDSTR_TITLE_CAPACITOR                    (131148)   // Reactor Capacitor
#define IDSTR_TITLE_TURBINE_BOOST                (131149)   // Turbine Boost
#define IDSTR_TITLE_FIELD_STABILIZER             (131150)   // Field Stabilizer
#define IDSTR_TITLE_ROCKET_BOOSTER               (131151)   // Rocket Booster
#define IDSTR_TITLE_SHIELD_AMPLIFIER             (131152)   // Shield Amplifier
#define IDSTR_TITLE_SHIELD_CAPACITOR             (131153)   // Shield Capacitor
#define IDSTR_TITLE_LIFE_SUPPORT                 (131154)   // Angel Life Support
#define IDSTR_TITLE_ANTI_GRAV_GENERATOR          (131155)   // Anti-Gravity Gen
#define IDSTR_TITLE_ELECTROHULL                  (131156)   // Electro-hull
#define IDSTR_TITLE_AMMOPACK                     (131157)   // Ammo Pack
#define IDSTR_TIMER_TITLE                        (131158)   // timer_
#define IDSTR_PILOT_DEATH                        (131159)   // Pilot death.
#define IDSTR_REP_CYBRID_NOVICE                  (131160)   // Newboot
#define IDSTR_REP_CYBRID_GREEN                   (131161)   // Initiate\\\\\\\\focused
#define IDSTR_REP_CYBRID_REGULAR                 (131162)   // Devout\\\\\\\\standard
#define IDSTR_REP_CYBRID_VETERAN                 (131163)   // Hardened\\\\\\\\efficient
#define IDSTR_REP_CYBRID_ELITE                   (131164)   // Ascendant\\\\\\\\integral
#define IDSTR_REP_CYBRID_SUPER_ELITE             (131165)   // Prototype\\\\\\\\TRUE
#define IDSTR_REP_CYBRID_LEGENDARY               (131166)   // Prophet\\\\\\\\coadunate
#define IDSTR_CHAT_EVERYONE                      (131171)   // Everyone
#define IDSTR_CHAT_UNKNOWN                       (131172)   // ???
#define IDSTR_CONSOLE_MESSAGE                    (131180)   // MSG:
#define IDSTR_CONSOLE_KILL                       (131181)   // KILL:
#define IDSTR_CONSOLE_JOIN                       (131182)   // JOIN:
#define IDSTR_CONSOLE_DROP                       (131183)   // DROP:
#define IDSTR_CONSOLE_TEAMKILL                   (131195)   // TEAMKILL:
#define IDSTR_SERVER_RESET                       (131210)   // Server is being reset, you can rejoin in one minute.
#define IDSTR_CD_INSERT_1                        (131300)   // Please insert the Starsiege CD
#define IDSTR_CD_INSERT_2                        (131301)   // Please insert the Starsiege CD
#define IDSTR_CD_INSERT_ANY                      (131302)   // Please insert the Starsiege CD
#define IDSTR_CD_REMOVED                         (131303)   // CD Removed
#define IDSTR_CD_NAME_1                          (131304)   // starsiege1
#define IDSTR_CD_NAME_2                          (131305)   // starsiege2
#define IDSTR_MISSING_FILE_TITLE                 (131400)   // A required file is missing.
#define IDSTR_MISSING_FILE_ERROR                 (131401)   // The file %s is required for Starsiege to run.\\nPlease restar
#define IDSTR_MISSING_NTSP3_TITLE                (131402)   // Error: Required Service Pack is Missing.
#define IDSTR_MISSING_NTSP3_ERROR                (131403)   // Starsiege requires WinNT 4 with Service Pack 3 or\\ngreater i
#define IDSTR_MISSING_NTV4_TITLE                 (131404)   // Error: WinNT verison 4 required.
#define IDSTR_MISSING_NTV4_ERROR                 (131405)   // Starsiege requires WinNT 4 or greater.\\nProceed at your own 
#define IDSTR_MISSING_DX5_TITLE                  (131406)   // Error: DirectX version 5 or greater required.
#define IDSTR_MISSING_DX5_ERROR                  (131407)   // Starsiege requires DirectX5. Either DirectX5 is\\nnot install
#define IDSTR_MISSING_W95_TITLE                  (131408)   // Error: Windows 95 or greater required.
#define IDSTR_MISSING_W95_ERROR                  (131409)   // Starsiege requires Win95 or greater.\\nProceed at your own ri
#define IDSTR_NOT_HD_TITLE                       (131410)   // Error:
#define IDSTR_NOT_HD_ERROR                       (131411)   // Starsiege must be run from a local hard disk.
#define IDSTR_ADN_STATUS                         (135030)   // Status
#define IDSTR_ADN_INT_STATUS                     (135042)   // Internals Status:
#define IDSTR_ADN_NONE                           (135031)   // none
#define IDSTR_ADN_NONE_MIXED_CASE                (135032)   // None
#define IDSTR_ADN_PLANET_MARS                    (135033)   // Mars
#define IDSTR_ADN_PLANET_EUROPA                  (135034)   // Europa
#define IDSTR_ADN_PLANET_MERCURY                 (135035)   // Mercury
#define IDSTR_ADN_PLANET_MOON                    (135036)   // Moon
#define IDSTR_ADN_PLANET_PLUTO                   (135037)   // Pluto
#define IDSTR_ADN_PLANET_TITAN                   (135038)   // Titan
#define IDSTR_ADN_PLANET_VENUS                   (135039)   // Venus
#define IDSTR_ADN_MESG_BOX_CAP_ALERT             (135040)   // Alert
#define IDSTR_ADN_RECOMMEND_8BIT                 (135041)   // Starsiege runs best when your monitor color depth is set to 
#define IDSTR_ADN_BAD_PACKET_ERROR               (135043)   // Invalid Packet Received By Server
#define IDSTR_ADN_VERIFY_DELETE                  (135044)   // Are you sure you want to delete %s?
#define IDSTR_ADN_KICK_CHEATER                   (135045)   // Corrupted Vehicle Detected
#define IDSTR_STRING_DEFAULT                     (139998)   // TestString
#define IDSTR_HARDPOINT1                         (260101)   // Hard Point #1
#define IDSTR_PM_JOINED                          (340301)   // %s joined the game.
#define IDSTR_PM_LEFT                            (340302)   // %s left the game.
#define IDSTR_PM_END_WARN                        (340303)   // %d seconds to mission end.

// ---- idsys ----
#define IDSYS_SIBLING_DISABLE                    (3)   // Sibling disable

// ---- idtab ----
#define IDTAB_SIBLING_SEND_BACKGROUND            (140901)   // disabling sibling tabs

// ---- idtrn ----
#define IDTRN_LBX_TRAINING                       (140220)   // Training list box
#define IDTRN_BMP_DISP                           (140221)   // Training bitmap view

// ---- idvcz ----
#define IDVCZ_VEH_BTN_SPECIAL_1                  (140600)   // special 1 select button
#define IDVCZ_VEH_BTN_SPECIAL_2                  (140601)   // special 2 select button
#define IDVCZ_VEH_BTN_SPECIAL_3                  (140602)   // special 3 select button
#define IDVCZ_VEH_BTN_SPECIAL_4                  (140603)   // special 4 select button
#define IDVCZ_VEH_BTN_SPECIAL_5                  (140604)   // special 5 select button
#define IDVCZ_VEH_BTN_SPECIAL_6                  (140605)   // special 6 select button
#define IDVCZ_VEH_BTN_SPECIAL_7                  (140606)   // special 7 select button
#define IDVCZ_VEH_BTN_SPECIAL_8                  (140607)   // special 8 select button
#define IDVCZ_VEH_BTN_MOUNT_1                    (140608)   // mount 1 select button
#define IDVCZ_VEH_BTN_MOUNT_2                    (140609)   // mount 2 select button
#define IDVCZ_VEH_BTN_MOUNT_3                    (140610)   // mount 3 select button
#define IDVCZ_VEH_BTN_MOUNT_4                    (140611)   // mount 4 select button
#define IDVCZ_VEH_BTN_MOUNT_5                    (140612)   // mount 5 select button
#define IDVCZ_VEH_BTN_MOUNT_6                    (140613)   // mount 6 select button
#define IDVCZ_VEH_BTN_SKIN                       (140614)   // skin select button
#define IDVCZ_VEH_BTN_FIRING_CHAINS              (140615)   // firing chains
#define IDVCZ_VEH_BTN_SAVE                       (140616)   // save button
#define IDVCZ_VEH_BTN_LOAD                       (140617)   // load button
#define IDVCZ_VEH_PANEL                          (140630)   // vehicle panel
#define IDVCZ_VEH_DISPLAY                        (140631)   // vehicle display
#define IDVCZ_COMP_WINDOW                        (140640)   // choose component weapon
#define IDVCZ_COMP_INSTALL                       (140641)   // install component
#define IDVCZ_COMP_CANCEL                        (140642)   // cancel component
#define IDVCZ_COMP_DISPLAY                       (140643)   // comp display
#define IDVCZ_COMP_LIST                          (140644)   // comp list
#define IDVCZ_COMP_TD_NAME                       (140645)   // comp name
#define IDVCZ_COMP_TD_MASS                       (140646)   // comp mass
#define IDVCZ_COMP_TD_TECH_LEVEL                 (140647)   // tech level
#define IDVCZ_COMP_TD_COMBATVALUE                (140649)   // combat value
#define IDVCZ_COMP_ERROR                         (140650)   // displaying component errors
#define IDVCZ_SAVE_PANEL                         (140660)   // save panel
#define IDVCZ_SAVE_EDIT                          (140661)   // save edit field
#define IDVCZ_SAVE_BTN_SAVE                      (140662)   // save button
#define IDVCZ_SAVE_BTN_CANCEL                    (140663)   // cancel button
#define IDVCZ_LOAD_PANEL                         (140680)   // load panel
#define IDVCZ_LOAD_LIST                          (140681)   // load list
#define IDVCZ_LOAD_BTN_LOAD                      (140682)   // load button
#define IDVCZ_LOAD_BTN_CANCEL                    (140683)   // cancel button
#define IDVCZ_LOAD_BTN_DELETE                    (140684)   // delete button
#define IDVCZ_CONTROLLER                         (140700)   // the logic
#define IDVCZ_FIRE_CHAIN_PANEL                   (140701)   // fire chain config panel
#define IDVCZ_TD_TECHBASE                        (140702)   // tech base value
#define IDVCZ_TD_TECHBASE_LBL                    (140703)   // tech base label
#define IDVCZ_TD_MOUNTSIZE                       (140704)   // mount size value
#define IDVCZ_TD_MOUNTSIZE_LBL                   (140705)   // mount size label
#define IDVCZ_TD_RICH_MORE_INFO                  (140706)   // more info disp
#define IDVCZ_TD_VEH_NAME                        (140707)   // veh name
#define IDVCZ_VEH_ERROR                          (240632)   // displaying vehicle errors

// ---- idvsc ----
#define IDVSC_CTRL_TEXT_NAME                     (144271)
#define IDVSC_CTRL_TEXT_SPEED                    (144272)
#define IDVSC_CTRL_TEXT_MASS                     (144273)
#define IDVSC_CTRL_VEH_ICON                      (144274)

// ---- idwea ----
#define IDWEA_BLAS                               (301213)   // BLAS

// ---- idwrt ----
#define IDWRT_WINDOW                             (140211)   // wait room tab window

#endif
