# 寮€鍙戣矾绾夸笌鐜

> 鏈枃瀹氫箟 Pulse 鐨?*闃舵璺嚎涓庨獙鏀堕棬绂?*锛屼互鍙婃瀯寤恒€佽皟璇曘€佹祴璇曠殑鍏蜂綋鍋氭硶銆?> 瑙勫垯绾︽潫瑙?[AGENTS.md](../AGENTS.md)锛屼骇鍝佷笌椤甸潰缁撴瀯瑙?[PROJECT.md](PROJECT.md)锛岄渶姹傛潯鐩 [REQUIREMENTS.md](REQUIREMENTS.md)銆?> 鏂囦腑鎵€鏈夎矾寰勩€佺増鏈潎鍦ㄦ湰鏈?*瀹為檯楠岃瘉**锛堣 搂15锛夈€?
---

## 1. 褰撳墠鐘舵€?
| 椤?| 鐘舵€?|
|---|---|
| 褰撳墠闃舵 | **Phase 1A 宸插畬鎴愶紙寰呯敤鎴烽獙鏀讹級**锛汸hase 1B **鏈紑濮?* |
| 浠ｇ爜 | `CMakeLists.txt`銆乣CMakePresets.json`銆乣cmake/PulseToolchainCheck.cmake`銆乣src/main.cpp`銆乣src/ui/mainwindow/MainWindow.{h,cpp}`銆乣src/CMakeLists.txt`銆乣src/ui/CMakeLists.txt` |
| 鍙繍琛屼骇鐗?| `D:/PulseBuild/<preset>/bin/Pulse.exe`锛堢┖绐楀彛锛屾爣棰?`Pulse`锛?|
| 涓嬩竴姝?| 绛夊緟鐢ㄦ埛楠屾敹 1A锛涢€氳繃鍚庡啀鎺堟潈 1B |

**闃舵闂ㄧ锛堢‖瑙勫垯锛?*

1. 杩涘叆 Phase *N* 鐨勫墠鎻愶細Phase *N鈭?* 鐨勯獙鏀堕」**鍏ㄩ儴閫氳繃**锛屼笖鐢ㄦ埛**鏄庣‘纭**銆?2. 姣忎釜闃舵缁撴潫蹇呴』锛欴ebug + Release 鏋勫缓閫氳繃 鈫?娴嬭瘯閫氳繃 鈫?瀹為檯杩愯楠岃瘉 鈫?鏇存柊鐩稿叧鏂囨。銆?3. **绂佹**鍦ㄤ笂涓€闃舵鏈獙鏀舵椂鑷姩杩涘叆涓嬩竴闃舵锛屼篃绂佹鎻愬墠涓烘湰闃舵涔嬪鐨勯樁娈甸摵浠ｇ爜銆?4. 闃舵鍐呭彂鐜扮殑闂浼樺厛鍦ㄥ綋鍓嶉樁娈典慨瀹岋紝涓嶅甫鐫€宸茬煡缂洪櫡杩涘叆涓嬩竴闃舵銆?
---

## 2. 寮€鍙戣矾绾挎€昏

| 闃舵 | 涓婚 | 鏁版嵁 | 涓昏椤甸潰 | 浜у嚭 |
|---|---|---|---|---|
| **P0** | 椤圭洰鍒濆鍖?| 鈥?| 鈥?| 瑙勮寖 + 鏋舵瀯 + 璺嚎鏂囨。 鉁?|
| **P1A** | Foundation | 鏃?| 鈥?| 鏋勫缓楠ㄦ灦 + 鍙惎鍔ㄧ┖绐楀彛 鉁咃紙寰呴獙鏀讹級 |
| **P1B** | UI Development | 鏃?| 鍏ㄩ儴 8 椤?| 瀹屾暣鐣岄潰楠ㄦ灦 猬?|
| **P2** | CPU & Memory Monitoring | 鐪熷疄 | OVERVIEW / CPU / MEMORY | 棣栨壒鐪熷疄鎸囨爣 + 閲囨牱閾捐矾 |
| **P3** | GPU Monitoring | 鐪熷疄 | OVERVIEW / GPU | GPU 鎸囨爣 + 鍘傚晢閫傞厤灞?|
| **P4** | Storage & Network Monitoring | 鐪熷疄 | OVERVIEW / STORAGE / NETWORK | 瀛樺偍涓庣綉缁滄寚鏍?|
| **P5** | Power Monitoring | 鐪熷疄 | OVERVIEW / POWER | 鐢垫簮/鐢垫睜鎸囨爣 |

渚濊禆鍏崇郴锛歅1A 鈫?P1B 鈫?P2 鈫?P3 鈫?P4 鈫?P5 涓ユ牸涓茶銆侾2 寤虹珛鐨勯噰鏍烽摼璺槸 P3鈥揚5 鐨勫叕鍏卞熀纭€锛?*涓嶅厑璁?*涓烘煇涓悗缁樁娈靛彟璧烽噰闆嗛€氳矾銆?
> Phase 1 鎷嗘垚 1A / 1B 涓や釜鍐呴儴姝ラ锛屽悇鑷嫭绔嬮獙鏀讹紝鐩殑鏄?*閬垮厤涓€娆℃€х敓鎴愬ぇ閲忎唬鐮?*銆?> 1A 鍙仛"鑳芥瀯寤恒€佽兘鍚姩"鐨勫湴鍩猴紱1B 鎵嶅仛鐣岄潰銆?
---

## 3. Phase 1锛歎I & Dashboard

**鐩爣**锛氬畬鎴?Pulse 鐨勫熀纭€妗岄潰 UI 涓庨〉闈㈢粨鏋勩€傝繖鏄?澹?+ 甯冨眬 + 瑙嗚"锛屼笉鍚换浣曠‖浠堕噰闆嗐€?
Phase 1 鎷嗘垚涓や釜鍐呴儴姝ラ锛?*鍒嗗埆楠屾敹**锛岀洰鐨勬槸閬垮厤涓€娆℃€х敓鎴愬ぇ閲忎唬鐮併€?
### 3.1 Phase 1A锛欶oundation锛堚渽 宸插畬鎴愶紝寰呯敤鎴烽獙鏀讹級

**鐩爣**锛氳椤圭洰"鑳介厤缃€佽兘鏋勫缓銆佽兘鍚姩涓€涓┖绐楀彛"锛屼笉鍋氫换浣曠晫闈€?
**浠诲姟**

- 鍒涘缓 `CMakeLists.txt`锛氶《灞傚叆鍙ｏ紝C++20锛宍project(... LANGUAGES CXX)`锛宍pulse_compile_options`锛圛NTERFACE锛夛紝Qt6 Widgets锛屼骇鐗╃洰褰曘€?- 鍒涘缓 `CMakePresets.json`锛歚mingw-debug` / `mingw-release`锛屽浐鍖?Qt / GCC / Ninja 璺緞涓?`compile_commands.json`銆?- 寤虹珛鍩虹鐩綍锛歚src/{app,core,platform,hardware,ui}`銆乣src/ui/{mainwindow,pages,widgets,theme}`銆乣resources/{qss,icons,fonts}`銆乣tests`銆乣cmake`銆?- 閰嶇疆 Qt Widgets锛歚find_package(Qt6 6.12 REQUIRED COMPONENTS Widgets)` + `qt_standard_project_setup()`锛堝惈 AUTOMOC锛夈€?- 鍒涘缓鏈€灏?MainWindow锛歚pulse::ui::MainWindow`锛坄Q_OBJECT`锛夛紝1280脳720锛堟渶灏?960脳600锛夛紝灞呬腑 `PULSE` 鍗犱綅銆?- Debug / Release 鍙屾瀯寤恒€?- 瀹為檯鍚姩绌虹獥鍙ｇ‘璁ゃ€?
**绾︽潫**

- 鍙垱寤?`pulse_ui`锛圫TATIC锛変笌 `pulse`锛圗XE锛変袱涓洰鏍囷紱`pulse_core` / `pulse_platform` / `pulse_hardware` 绛夊埌鏈夌湡瀹炴簮鐮佸啀寤恒€?- 涓嶅缓绌虹殑鐩爣銆佷笉閾哄崰浣嶇┖鏂囦欢銆?- 涓嶅仛 Sidebar銆乀opBar銆佷换浣曢〉闈€佷换浣曞浘琛ㄣ€佷换浣曚富棰?QSS銆佷换浣曢噰闆嗐€?
**楠屾敹**

- `cmake --preset mingw-debug` 涓?`mingw-release` 鍧囬厤缃垚鍔熴€?- 涓や釜 preset 鍧囨瀯寤洪€氳繃锛屼笖**闆舵柊澧炶鍛?*銆?- `Pulse.exe` 鑳藉惎鍔紝绐楀彛鏍囬姝ｇ‘锛屾渶灏忓昂瀵哥敓鏁堛€?- Debug 甯︽帶鍒跺彴銆丷elease 涓?GUI 瀛愮郴缁燂紙涓嶅脊鎺у埗鍙帮級銆?- 鏋勫缓鐩綍浣嶄簬绾?ASCII 璺緞锛堟簮鐮佽矾寰勫惈涓枃鏃?moc 鏃犳硶鍐欏叆锛岃 搂14 鎺掗敊鎵嬪唽锛夈€?
**1A 瀹炴祴缁撴灉锛?026-11-05锛?*

| 椤?| 缁撴灉 |
|---|---|
| `cmake --preset mingw-debug` | 鎴愬姛锛汣XX = GNU 13.1.0锛坄D:/Qt/Tools/mingw1310_64/bin/g++.exe`锛夛紱鏋勫缓鐩綍 `D:/PulseBuild/mingw-debug` |
| Debug 鏋勫缓 | 8 姝ュ叏閮ㄦ垚鍔燂紝**0 warning**锛涗骇鐗?1.80 MB |
| `cmake --preset mingw-release` | 鎴愬姛锛涙瀯寤虹洰褰?`D:/PulseBuild/mingw-release` |
| Release 鏋勫缓 | 8 姝ュ叏閮ㄦ垚鍔燂紝**0 warning**锛涗骇鐗?97 KB |
| Debug 鍚姩 | 杩涚▼瀛樻椿銆佺獥鍙ｆ爣棰?`Pulse`銆佺獥鍙ｅ彞鏌勬湁鏁堬紱PE 瀛愮郴缁?= 3锛圕onsole锛?|
| Release 鍚姩 | 杩涚▼瀛樻椿銆佺獥鍙ｆ爣棰?`Pulse`銆佺獥鍙ｅ彞鏌勬湁鏁堬紱PE 瀛愮郴缁?= 2锛圙UI锛屾棤鎺у埗鍙帮級 |
| Qt DLL | `Qt6Widgets / Qt6Core / Qt6Gui` 鍏ㄩ儴鏉ヨ嚜 `D:\Qt\6.12.0\mingw_64\bin`锛宍Qt6Core.dll` FileVersion = 6.12.0.0 |
| MinGW 杩愯搴?| `libstdc++-6 / libgcc_s_seh-1 / libwinpthread-1` 鍏ㄩ儴鏉ヨ嚜 `D:\Qt\Tools\mingw1310_64\bin`锛屾棤 DLL 娣风敤 |
| 鍏抽棴 | 鍚戠獥鍙ｅ彂閫?WM_CLOSE 鈫?杩涚▼閫€鍑猴紝exit code 0 |
| 鏋勫缓鐩綍 | `D:/PulseBuild/<preset>`锛堜粨搴撳 ASCII 璺緞锛涗粨搴撳唴 `build/` 鍥?moc 闄愬埗涓嶅彲鐢紝瑙?搂9.3锛?|

### 3.2 Phase 1B锛歎I Development锛堚瑴 鏈紑濮嬶級

**鐩爣**锛氬湪 1A 鐨勫湴鍩轰笂鍋氬嚭瀹屾暣鐣岄潰楠ㄦ灦锛屼粛鐒?*涓嶆帴鐪熷疄鏁版嵁**銆?
**浠诲姟**

- `Sidebar` 涓?`TopBar`銆?- Overview 浠〃鐩橈細CPU / GPU / Memory 鏍稿績鍗★紝Network 澶у崱锛堝惈瓒嬪娍鍥撅級锛孲torage / Power 绱у噾鎽樿銆?- 鍏釜纭欢璇︽儏椤碉細鍚勮嚜鐙珛甯冨眬锛屼笉鏄椤靛崱鐗囩殑澶嶅埗鏀惧ぇ銆?- `Settings` 椤甸鏋躲€?- 椤甸潰瀵艰埅锛坄QStackedWidget` 鍒囨崲锛変笌**鍗＄墖鐐瑰嚮璺宠浆**銆?- `QPainter` 鍥捐〃缁勪欢锛坄ChartWidget` / `SparklineChart`锛夛紝绌哄€兼柇绾裤€?- 涓婚锛歚Theme` token + 鍗曚竴 QSS 鏂囦欢锛堥厤鑹茶 AGENTS 搂8.2锛夈€?- UI 瑙嗚楠屾敹銆?
**绾︽潫**

- 涓嶆帴鍏ョ湡瀹炵‖浠舵暟鎹紱涓嶅疄鐜颁换浣?Windows 纭欢 API锛涗笉瀹炵幇鍚庡彴閲囬泦绾跨▼銆?- 涓嶄娇鐢ㄩ殢鏈烘暟鍐掑厖鐪熷疄鏁版嵁锛涙湭瀹炵幇瀛楁鏄剧ず `N/A` / `Unavailable`锛屾垨鏄庣‘鏍囨敞 `DEMO` 鐨勯潤鎬佸崰浣嶅€笺€?- Overview 蹇呴』閬靛畧 PROJECT 搂3.1 鐨勫畾浣嶄笌鍗＄墖瑙勬牸銆?- 寤鸿瀹炵幇椤哄簭锛歍heme/QSS 鈫?涓荤獥鍙ｉ鏋讹紙TopBar + Sidebar + 绌哄唴瀹瑰尯锛夆啋 Overview 鈫?6 涓鎯呴〉 鈫?Settings 鈫?鍥捐〃缁勪欢 鈫?瑙嗚鎵撶（銆傛瘡瀹屾垚涓€姝ラ兘淇濇寔鍙瀯寤恒€佸彲鍚姩銆?
**楠屾敹**

- 绋嬪簭鍙惎鍔紝鎵€鏈夐〉闈㈡甯告樉绀猴紝鏃犲穿婧冦€?- 宸︿晶瀵艰埅鍒囨崲姝ｅ父锛涚┖鐧?寮傚父鐘舵€佷笉瀵艰嚧宕╂簝銆?- 棣栭〉 6 寮犵‖浠跺崱鐗囧潎鑳借烦杞埌瀵瑰簲璇︽儏椤点€?- 绐楀彛缂╂斁姝ｅ父锛?280脳720 / 1920脳1080 / 鏈€灏忓昂瀵革級锛孶I 鏃犳槑鏄炬孩鍑恒€佹棤鏂囧瓧鎴柇銆?- Debug 涓?Release 鍧囨瀯寤洪€氳繃銆佹棤鏂板璀﹀憡銆?- 瑙嗚绗﹀悎娣辫壊鍩鸿皟涓?token 绾︽潫銆?
---

## 4. Phase 2锛欳PU & Memory Monitoring

**鐩爣**锛氭墦閫?閲囬泦 鈫?蹇収 鈫?缂撳瓨 鈫?椤甸潰"鐨勭湡瀹炴暟鎹摼璺紝鍏堣鐩?CPU 涓?Memory銆?
**浠诲姟**

- 寤虹珛閲囨牱绾跨▼锛坄MonitorService` + `SamplerWorker`锛夈€乣SystemSnapshot`銆乣SnapshotStore`銆?- CPU锛氫娇鐢ㄧ巼锛堟€伙級銆佸瀷鍙枫€佹牳蹇冩暟銆佺嚎绋嬫暟銆佸綋鍓嶉鐜囷紙**闇€纭閲囬泦鍙ｅ緞涓庡噯纭€?*锛夈€?- CPU 娓╁害锛氬崟鐙瘎浼帮紱鏅€?Win32 API 鏃犳硶閫氱敤璇诲彇锛?*娌℃湁鍙潬鏉ユ簮灏辨樉绀?`Unavailable`**銆?- Memory锛氭€荤墿鐞嗗唴瀛樸€佸凡鐢ㄣ€佸彲鐢ㄣ€佷娇鐢ㄧ巼锛坄GlobalMemoryStatusEx`锛夈€?- 椤甸潰鑱斿姩锛氱湡瀹炴暟鎹悓鏃剁敤浜?Overview 鐨?CPU/Memory 鍗＄墖銆丆PU 椤点€丮EMORY 椤点€?- 鍘嗗彶鏇茬嚎鎺?`SnapshotStore` 鐨勬湁鐣岀幆褰㈢紦瀛樸€?- 鏁版嵁鐘舵€佷簲鎬侊紙`Loading/Available/Unavailable/Error/Stale`锛夊湪 UI 鐢熸晥銆?
**鎶€鏈柟鍚?*锛歐indows PDH锛坄PdhAddEnglishCounterW`锛夈€乣CallNtPowerInformation`銆乣GlobalMemoryStatusEx`銆佹敞鍐岃〃 / `GetLogicalProcessorInformationEx`銆?
**楠屾敹**

- CPU 浣跨敤鐜囦笌浠诲姟绠＄悊鍣?*鍚堢悊瀵圭収**锛堝悓閲忕骇锛屽厑璁稿彛寰勫樊寮備絾蹇呴』鑳借В閲婏級銆?- Memory 鏁版嵁涓?Windows 绯荤粺淇℃伅瀵圭収涓€鑷淬€?- 鏁版嵁鍒锋柊绋冲畾锛? s 鍛ㄦ湡鏃犺烦鍙樺爢绉級锛沀I 涓嶉樆濉炪€?- 閲囬泦澶辫触鏃剁姸鎬佹纭樉绀猴紝涓嶆樉绀?0銆佷笉宕╂簝銆?- 鍘嗗彶缂撳瓨鏈夌晫锛?00 鐐癸級锛岄暱璺戞棤鍐呭瓨澧為暱銆?
---

## 5. Phase 3锛欸PU Monitoring

**鐩爣**锛氭帴鍏?GPU 鐪熷疄鏁版嵁銆備紭鍏堟敮鎸?NVIDIA锛屾灦鏋勪笂涓?AMD / Intel 鐣欐墿灞曚綅銆?
**浠诲姟**

- GPU 鍨嬪彿銆佷娇鐢ㄧ巼銆佹俯搴︺€佹樉瀛樻€婚噺銆佹樉瀛樹娇鐢ㄩ噺銆佹牳蹇冮鐜囷紙鏀寔鏃讹級銆佸姛鑰楋紙鏀寔鏃讹級銆侀鎵囪浆閫燂紙鏀寔鏃讹級銆?- Overview GPU 鍗＄墖銆丟PU 璇︽儏椤点€丟PU 鍘嗗彶鏇茬嚎鑱斿姩銆?- 鍘傚晢閫傞厤灞傝惤鍦帮細`SensorBackend` + 杩愯鏃跺姩鎬佸姞杞斤紙NVML / ADLX锛孖ntel 鍚庣画璇勪及锛夈€?
**鎶€鏈柟鍚?*锛歐indows GPU Performance Counters / PDH锛汵VIDIA NVAPI锛汚MD ADLX锛汭ntel 鐩稿叧鎺ュ彛锛堝悗缁瘎浼帮級銆?
**绾︽潫**

- 涓嶅亣璁炬墍鏈?GPU 鏀寔鐩稿悓浼犳劅鍣ㄣ€?- **鏄惧瓨鍗犵敤 鈮?GPU 鏍稿績浣跨敤鐜?*锛屼袱鑰呬笉鍙贩鐢ㄣ€?- 涓嶈兘鎶婃煇涓€瀹跺巶鍟?SDK 褰撲綔鎵€鏈夋樉鍗＄殑閫氱敤鏂规銆?- 姣忛」鏁版嵁蹇呴』鏍囨槑鏄惁鐪熷疄鍙敤锛涚己澶卞嵆 `Unavailable`銆?
**楠屾敹**

- 鑳芥纭瘑鍒湰鏈烘敮鎸佺殑 GPU銆?- 鍙敤鎸囨爣绋冲畾閲囬泦锛涗笉鏀寔鐨勬寚鏍囨纭樉绀?`Unavailable`銆?- 閲囬泦澶辫触涓嶅鑷存暣涓蒋浠跺穿婧冦€?- CPU / Memory 鏃㈡湁鍔熻兘涓嶅彈褰卞搷銆?
---

## 6. Phase 4锛歋torage & Network Monitoring

**鐩爣**锛氭帴鍏ョ‖鐩樹笌缃戠粶鐩戞帶銆?
**Storage 浠诲姟**

- 鍨嬪彿銆佺被鍨嬶紙SSD/HDD锛夈€佹€诲閲忋€佸凡鐢ㄣ€佸墿浣欍€佸疄鏃惰閫熴€佸疄鏃跺啓閫熴€佹俯搴︼紙鏀寔鏃讹級銆丼MART 鍋ュ悍锛堟敮鎸佹椂锛夈€?- 鎶€鏈柟鍚戯細Windows Storage API銆乣DeviceIoControl`銆丼MART銆佸繀瑕佺殑绯荤粺鎺ュ彛銆?
**Storage 绾︽潫**

- 鍖哄垎**鐗╃悊纭洏**涓?*閫昏緫鍒嗗尯**銆?- 鏄庣‘ Overview 瀹归噺缁熻鍙ｅ緞锛堝緟鍐崇瓥锛岃 AGENTS 闄勫綍 B锛夈€?- 涓嶆敮鎸?SMART 鐨勮澶囨甯告樉绀?`Unavailable`銆?- 閬垮厤楂橀銆佷笉蹇呰鐨勬帰娴嬶紙娓╁害/SMART 璧版參閫熼€氶亾锛夈€?
**Network 浠诲姟**

- 缃戝崱鍚嶇О銆佺被鍨嬨€佽繛鎺ョ姸鎬併€佸疄鏃朵笅杞?涓婁紶閫熺巼銆佺疮璁′笅杞?涓婁紶娴侀噺銆?- 鎶€鏈柟鍚戯細`GetIfTable2`銆両P Helper API锛涢€熺巼鐢辩浉閭婚噰鏍风疮璁″瓧鑺傚樊鍊艰绠椼€?
**Network 绾︽潫**锛氬繀椤诲鐞嗙綉鍗℃柇寮€銆侀噸杩炪€佸缃戝崱銆佺綉鍗″垏鎹€佽鏁板櫒閲嶇疆銆侀噰鏍烽棿闅斿彉鍖栥€?
**楠屾敹**

- 纭洏瀹归噺涓庤祫婧愮鐞嗗櫒鍚堢悊涓€鑷达紙鍏佽 GiB 杩涗綅宸紓锛夈€?- 璇诲啓閫熷害閲囬泦姝ｅ父锛涙棤 IO 鏃惰鏁板悎鐞嗭紙涓嶆槸鍥哄畾 0 涔熶笉鏄贡璺筹級銆?- 缃戠粶涓婁笅琛岄€熺巼涓庡疄闄呯綉缁滄椿鍔ㄥ悎鐞嗕竴鑷淬€?- 澶氱綉鍗″満鏅笅琛屼负鏄庣‘涓斾笌鏂囨。涓€鑷淬€?- 椤甸潰鍒锋柊姝ｅ父锛涗笉褰卞搷鍓嶄笁涓樁娈靛凡鏈夊姛鑳姐€?
---

## 7. Phase 5锛歅ower Monitoring

**鐩爣**锛氭帴鍏ョ數婧愪笌鐢垫睜鐘舵€併€?
**浠诲姟**

- 鐢垫睜鐢甸噺銆佸厖鐢电姸鎬併€佸鎺ョ數婧愮姸鎬併€佸綋鍓嶅姛鐜囷紙鏀寔鏃讹級銆佺數姹犲仴搴峰害锛堟敮鎸佹椂锛夈€佸叾浠栧悎鐞嗕俊鎭€?- 鎶€鏈柟鍚戯細`GetSystemPowerStatus`銆乄indows Power API銆佸繀瑕佺殑鐢垫睜璁惧鎺ュ彛銆?- Overview Power 鍗＄墖涓?POWER 璇︽儏椤佃仈鍔ㄣ€?
**绾︽潫**

- 鍙板紡鏈烘棤鐢垫睜鏃舵樉绀?鏃犵數姹?鐘舵€侊紝**涓嶅緱鏄剧ず 0%**銆?- 鍔熺巼涓庡仴搴峰害骞堕潪鎵€鏈夎澶囧彲璇汇€?- 蹇呴』姝ｇ‘澶勭悊鍏呯數 / 鏀剧數 / 婊＄數 / 浠呭鎺ョ數婧愬洓绉嶇姸鎬併€?
**楠屾敹**

- 鐢垫睜鐘舵€佽瘑鍒纭紱鎻掓嫈鐢垫簮鍚庡厖鐢?鏀剧數鐘舵€佹纭垏鎹€?- 鍙板紡鏈烘棤鐢垫睜鍦烘櫙姝ｅ父锛屾棤寮傚父鎸囨爣銆?- 涓嶅彲鐢ㄦ寚鏍囨樉绀烘纭€?- 涓嶅奖鍝嶅墠闈㈡墍鏈夐樁娈靛凡鏈夊姛鑳姐€?
---

## 8. 鐜鍩虹嚎

| 缁勪欢 | 璺緞 | 鐗堟湰锛堝疄娴嬶級 |
|---|---|---|
| OS | 鈥?| Windows 10 瀹跺涵涓枃鐗?10.0.19045锛?2 閫昏緫鏍革級 |
| Qt | `D:/Qt/6.12.0/mingw_64` | 6.12.0 |
| MinGW-w64 | `D:/Qt/Tools/mingw1310_64` | GCC/G++ 13.1.0锛坸86_64-posix-seh-rev1锛?|
| CMake | `D:/Qt/Tools/CMake_64/bin/cmake.exe` | 3.30.5 |
| CTest | `D:/Qt/Tools/CMake_64/bin/ctest.exe` | 3.30.5 |
| Ninja | `D:/Qt/Tools/Ninja/ninja.exe` | 1.12.1 |
| GDB | `D:/Qt/Tools/mingw1310_64/bin/gdb.exe` | 闅?MinGW 鎻愪緵 |
| windeployqt | `D:/Qt/6.12.0/mingw_64/bin/windeployqt.exe` | 6.12.0 |

**涓嶅彲鏇夸唬**锛氫笉寰椾娇鐢?MSVC銆乂isual Studio銆佸叾浠?Qt 鐗堟湰銆乣D:\mingw64` 涓嬬殑 GCC 16.2銆佺郴缁熻嚜甯?CMake銆?**涓嶈閲嶅瀹夎鎴?淇"宸茬粡閰嶇疆濂界殑寮€鍙戠幆澧?*鈥斺€旂幆澧冨凡楠岃瘉鍙敤銆?
---

## 9. 缁堢鐜鍑嗗锛堝繀璇伙級

### 9.1 PATH 涓繀椤诲寘鍚殑涓や釜鐩綍

```powershell
$env:PATH = 'D:\Qt\Tools\mingw1310_64\bin;D:\Qt\6.12.0\mingw_64\bin;' + $env:PATH
```

- `D:\Qt\Tools\mingw1310_64\bin`锛?*蹇呴渶**銆俙g++.exe` 娲剧敓鐨?`cc1plus.exe` 渚濊禆璇ョ洰褰曠殑杩愯搴?DLL锛涚己澶辨椂缂栬瘧**闈欓粯澶辫触**锛堥€€鍑虹爜 `-1073741515` / `0xC0000135`锛屾棤閿欒鏂囨湰锛夈€?- `D:\Qt\6.12.0\mingw_64\bin`锛氳繍琛屾椂鍔犺浇 `Qt6Core.dll` 绛夛紝浠ュ強 `windeployqt`銆?
### 9.2 鏄惧紡鎸囧畾宸ュ叿

- 涓€寰嬬敤缁濆璺緞璋冪敤 CMake / Ninja锛屾垨鍦?preset 涓浐鍖栥€?- **蹇呴』鏄惧紡浼?`CMAKE_CXX_COMPILER`**锛氭湰鏈哄疄娴?CMake 3.30.5 鍦ㄨ嚜鍔ㄦ帰娴?C++ 缂栬瘧鍣ㄩ樁娈典細宕╂簝锛坄0xC0000409`锛屾棤杈撳嚭锛夛紱鏄惧紡鎸囧畾鍚庢甯搞€?- 涓枃璺緞瀵艰嚧鎺у埗鍙颁贡鐮佹椂鎵ц `chcp 65001`锛堜粎鏄剧ず闂锛屼笉褰卞搷鏋勫缓锛夈€?
### 9.3 涓枃璺緞涓?moc锛堝凡鐭ラ檺鍒讹紝1A 鏃堕渶澶勭悊锛?
婧愮爜浣嶄簬 `D:\Agent椤圭洰寮€鍙慭Pulse`锛堝惈涓枃锛夈€傚凡瀹炴祴锛?
- `moc.exe` **鏃犳硶鍚戝惈闈?ASCII 瀛楃鐨勮矾寰勫啓鍑?`.cpp`**锛歚moc: Cannot create ... Error: Invalid argument`銆?- 鍚屼竴浠芥簮鐮併€佸悓鏍峰弬鏁帮紝杈撳嚭鏀瑰埌 ASCII 璺緞鍒?*鎴愬姛**銆?- 婧愮爜鐣欏湪涓枃璺緞鏈韩娌￠棶棰橈細moc **璇诲彇**涓枃璺緞姝ｅ父锛宍g++` 缂栬瘧銆乣ninja` 璋冨害涔熸甯革紱澶辫触鍙彂鐢熷湪 Qt 宸ュ叿**鍐?*涓枃璺緞鏃躲€?
**鍐冲畾锛圥hase 1A 宸插疄鏂斤級**锛氶噰鐢ㄦ柟妗?1 鈥斺€?鏋勫缓鐩綍鏀惧湪浠撳簱澶栫殑绾?ASCII 璺緞 `D:/PulseBuild/<preset>`锛屾簮鐮佷繚鎸佺幇鐘躲€備粨搴撳唴涓嶅垱寤?`build/`銆?
> 鑻ュ皢鏉ュ笇鏈涙瀯寤虹洰褰曞洖鍒颁粨搴撳唴锛岄渶鍏堟暣浣撹縼绉讳粨搴撳埌 ASCII 璺緞锛堟柟妗?2锛夛紝骞朵笌鐢ㄦ埛纭銆傚綋鍓嶄笉鍚敤銆?
---

## 10. 鏋勫缓

### 10.1 杈撳嚭绾﹀畾

| 椤?| 绾﹀畾 |
|---|---|
| 鏋勫缓鏍圭洰褰?| `D:/PulseBuild/<presetName>/`锛堜粨搴撳 ASCII 璺緞锛屼笉杩涚増鏈簱锛涘師鍥犺 搂9.3锛?|
| 鍙墽琛屾枃浠?| `D:/PulseBuild/<presetName>/bin/Pulse.exe` |
| 闈欐€佸簱 | `D:/PulseBuild/<presetName>/lib/` |
| 娴嬭瘯 | `D:/PulseBuild/<presetName>/bin/tests/`锛圥hase 1B 璧凤級 |
| 缂栬瘧鏁版嵁搴?| `D:/PulseBuild/<presetName>/compile_commands.json` |

### 10.2 CMakePresets.json锛圥hase 1A 宸插垱寤猴級

瀹為檯鏂囦欢瑙佷粨搴撴牴鐩綍 `CMakePresets.json`锛屾牳蹇冮厤缃細

```json
{
  "version": 6,
  "cmakeMinimumRequired": { "major": 3, "minor": 30, "patch": 0 },
  "configurePresets": [
    {
      "name": "base",
      "hidden": true,
      "generator": "Ninja",
      "binaryDir": "D:/PulseBuild/${presetName}",
      "cacheVariables": {
        "CMAKE_PREFIX_PATH": "D:/Qt/6.12.0/mingw_64",
        "CMAKE_CXX_COMPILER": "D:/Qt/Tools/mingw1310_64/bin/g++.exe",
        "CMAKE_MAKE_PROGRAM": "D:/Qt/Tools/Ninja/ninja.exe",
        "CMAKE_EXPORT_COMPILE_COMMANDS": "ON"
      }
    },
    { "name": "mingw-debug", "inherits": "base", "cacheVariables": { "CMAKE_BUILD_TYPE": "Debug" } },
    { "name": "mingw-release", "inherits": "base", "cacheVariables": { "CMAKE_BUILD_TYPE": "Release" } }
  ],
  "buildPresets": [
    { "name": "mingw-debug", "configurePreset": "mingw-debug" },
    { "name": "mingw-release", "configurePreset": "mingw-release" }
  ],
  "testPresets": [
    {
      "name": "mingw-debug",
      "configurePreset": "mingw-debug",
      "output": { "outputOnFailure": true },
      "execution": { "jobs": 12 }
    }
  ]
}
```

> 椤圭洰 `project(...)` 浣跨敤 **`LANGUAGES CXX`**锛堝凡楠岃瘉鍙敤锛夛紝涓嶈鏈粡纭鏀规垚 `C CXX`銆?> `binaryDir` 蹇呴』鏄函 ASCII 璺緞锛埪?.3锛夛紝褰撳墠鍥哄畾涓?`D:/PulseBuild/${presetName}`锛涗笉瑕佹敼鍥炰粨搴撳唴鐨?`out/build`銆?
### 10.3 甯哥敤鍛戒护

```powershell
$env:PATH = 'D:\Qt\Tools\mingw1310_64\bin;D:\Qt\6.12.0\mingw_64\bin;' + $env:PATH
$cmake = 'D:\Qt\Tools\CMake_64\bin\cmake.exe'

& $cmake --preset mingw-debug
& $cmake --build --preset mingw-debug
& $cmake --build --preset mingw-release
& 'D:\Qt\Tools\CMake_64\bin\ctest.exe' --preset mingw-debug
D:\PulseBuild\mingw-debug\bin\Pulse.exe
```

鍙戝竷鏋勫缓锛歚--preset mingw-release`銆備究鎼哄寲鐢?`windeployqt`锛堜粎鎵撳寘鏃剁敤锛屼笉杩涘叆鏃ュ父娴佺▼锛夈€?
---

## 11. VS Code

**鎵╁睍**锛歚ms-vscode.cpptools`銆乣ms-vscode.cmake-tools`銆侊紙鍙€夛級`twxs.cmake`銆?
**`.vscode/settings.json` 瑕佺偣**

```json
{
  "cmake.useCMakePresets": "always",
  "cmake.configureOnOpen": false,
  "C_Cpp.default.compilerPath": "D:/Qt/Tools/mingw1310_64/bin/g++.exe",
  "C_Cpp.default.cppStandard": "c++20",
  "C_Cpp.default.intelliSenseMode": "windows-gcc-x64",
  "C_Cpp.default.configurationProvider": "ms-vscode.cmake-tools",
  "files.encoding": "utf8",
  "files.eol": "\n",
  "editor.rulers": [120]
}
```

- Kit 鍙€?`MinGW GCC 13.1.0`锛坄D:/Qt/Tools/mingw1310_64/bin/g++.exe`锛夛紝**缁濅笉閫?MSVC**銆?- 璋冭瘯鐢?gdb锛歚miDebuggerPath` 鎸囧悜 `D:/Qt/Tools/mingw1310_64/bin/gdb.exe`锛屽苟鍦?`environment` 涓妸涓や釜 Qt/MinGW `bin` 鐩綍鏀捐繘 `PATH`锛堝惁鍒欏惎鍔ㄧ己 DLL锛夈€?
---

## 12. 娴嬭瘯

- 妗嗘灦锛?*Qt Test**锛坄Qt6::Test`锛夛紝涓嶅紩鍏?Catch2 / GoogleTest銆?- 鍛藉悕锛歚tst_<妯″潡>_<涓婚>`锛屽 `tst_core_seriesring`銆乣tst_core_units`銆乣tst_core_monitor`銆?- 蹇呮祴锛歚Metric`/`DataStatus` 涓嶅彉寮忋€乣SeriesRing` 鐜舰瑕嗙洊涓庣┖鍊笺€乣Units` 鏍煎紡鍖栦笌 `N/A`銆侀噰鏍疯皟搴︼紙Fake provider锛夈€佸け璐モ啋鐘舵€佹槧灏勩€?- 涓嶆祴锛氱湡瀹?PDH/DXGI 杩斿洖鍊笺€丼MART 鏉冮檺琛屼负銆佸儚绱犵骇澶栬锛堟敼浜哄伐楠岃瘉锛夈€?- 鍗曞厓娴嬭瘯**涓嶅緱瑙︾鐪熷疄纭欢**锛涚‖浠朵竴寰嬮€氳繃 `I*Provider` 娉ㄥ叆 Fake銆?- 绾跨▼鐩稿叧鐢?`QSignalSpy` + `QTRY_COMPARE`锛岀姝?`QTest::qSleep` 纭瓑銆?- 杩愯锛歚ctest --preset mingw-debug`锛堝崟娴嬪姞 `-R <name> -V`锛夈€?
---

## 13. 浠ｇ爜椋庢牸涓庢棩蹇?
- 鍛藉悕銆佹牸寮忋€丵t 鐢ㄦ硶瑙?AGENTS 搂7锛涢厤鑹?甯冨眬瑙?AGENTS 搂8銆?- 缂栫爜 UTF-8锛堟棤 BOM锛夈€丩F銆? 绌烘牸銆佽瀹?120銆佹枃浠舵湯灏剧┖琛屻€?- 鍒嗙被鏃ュ織锛歚pulse.core` / `pulse.platform` / `pulse.hardware` / `pulse.ui` / `pulse.app`銆?- 涓存椂鎺掓煡锛歚$env:QT_LOGGING_RULES = 'pulse.*.debug=true'`锛涙彁浜ゅ墠绉婚櫎涓存椂 `qDebug`銆?- Win32 澶辫触蹇呴』璁板綍 `GetLastError()` 鏁板€?+ `FormatMessageW` 鏂囨湰銆?
---

## 14. 鎺掗敊鎵嬪唽

| 鐜拌薄 | 鍘熷洜 | 澶勭悊 |
|---|---|---|
| 缂栬瘧鐬棿澶辫触銆佹棤杈撳嚭銆侀€€鍑虹爜 `-1073741515` | PATH 缂?MinGW `bin`锛宍cc1plus` 鎵句笉鍒拌繍琛屽簱 | 鎸?搂9.1 璁剧疆 PATH |
| CMake 閰嶇疆宕╂簝锛坄0xC0000409`锛屾棤杈撳嚭锛?| 鑷姩鎺㈡祴缂栬瘧鍣ㄦ墍鑷?| 鏄惧紡浼?`CMAKE_CXX_COMPILER`锛坧reset 宸插浐鍖栵級 |
| `Could NOT find Qt6` | `CMAKE_PREFIX_PATH` 鏈寚鍚?Qt | 鐢?preset锛屾垨鏄惧紡鎸囧畾 Qt 璺緞 |
| `CMAKE_MAKE_PROGRAM is not set` | PATH 鏃?ninja 涓旀湭鎸囧畾 | preset 宸叉寚瀹?|
| `moc: Cannot create <鍚腑鏂囩殑璺緞>` | moc 鏃犳硶鍐欏叆闈?ASCII 璺緞 | 鏋勫缓鐩綍蹇呴』鍦?ASCII 璺緞锛埪?.3锛夛紝鐢?preset 鍗冲彲 |
| 鍚姩鍗抽€€鍑?/ 缂?`Qt6Core.dll` | 杩愯鏃舵壘涓嶅埌 Qt DLL | 鎶?Qt `bin` 鍔犲叆 PATH锛屾垨 `windeployqt` |
| `undefined reference to __imp_...` | 娣风敤 MSVC 搴撴垨鍏朵粬 MinGW | 妫€鏌?kit 涓庣紪璇戝櫒锛屽垹瀵瑰簲鏋勫缓鐩綍閲嶅缓 |
| QSS 淇敼鏃犳晥鏋?| 璧勬簮鏈噸缂栬瘧鎴栬矾寰勯敊璇?| 妫€鏌?`pulse.qrc`銆侀噸鏂版瀯寤?|
| 涓枃璺緞杈撳嚭涔辩爜 | 鎺у埗鍙伴潪 UTF-8 | `chcp 65001` |
| 鎹?preset 鍚庣紦瀛樺啿绐?| 澶嶇敤鍚屼竴鏋勫缓鐩綍 | 鍒犻櫎 `D:/PulseBuild/<preset>` 閲嶆柊閰嶇疆 |
| `PdhAddEnglishCounterW` 澶辫触 | 璇敤鏈湴鍖栬鏁板櫒鍚?| 涓€寰嬬敤 English 璁℃暟鍣?API |

---

## 15. 瀹炴祴璁板綍

### 15.1 鐜楠岃瘉锛?026-11-04锛?
| 楠岃瘉椤?| 鏂瑰紡 | 缁撴灉 |
|---|---|---|
| CMake / Ninja / GCC / Qt 鐗堟湰 | `--version`銆乣qmake -query QT_VERSION` | 3.30.5 / 1.12.1 / 13.1.0 / 6.12.0 鉁?|
| C++20 鏀寔 | `g++ -std=c++20` + `std::optional` | `__cplusplus=202002` 鉁?|
| Qt Widgets 鏈€灏忓伐绋?| find_package + 閾炬帴 + `-platform offscreen` 杩愯锛?*鏃?Q_OBJECT**锛屾湭瑙﹀彂 moc锛?| 閰嶇疆 3.4 s銆佹瀯寤?4 姝ャ€佽繍琛?exit 0 鉁?|
| 鏃?MinGW `bin` 鏃剁紪璇?| 缁濆璺緞璋冪敤 g++ | 闈欓粯澶辫触锛宔xit `-1073741515` 鈿狅笍 |
| CMake 鑷姩鎺㈡祴缂栬瘧鍣?| 涓嶄紶 `CMAKE_CXX_COMPILER` | 宕╂簝 `0xC0000409` 鈿狅笍 |
| 涓枃璺緞涓嬬殑 moc | `moc -o <涓枃璺緞>` vs `moc -o <ASCII 璺緞>` | 涓枃璺緞澶辫触銆丄SCII 鎴愬姛 鈿狅笍 |

> 缁撹锛氬伐鍏烽摼鍙敤銆備笁涓?鈿狅笍 椤癸紙PATH銆佽嚜鍔ㄦ帰娴嬬紪璇戝櫒銆佷腑鏂囪矾寰?moc锛夋槸**蹇呴』閬靛畧鐨勬搷浣滃墠鎻?*锛屼笉鏄緟淇缂洪櫡锛汸hase 1A 钀藉湴鏃舵寜 搂9.3 澶勭悊鏋勫缓鐩綍浣嶇疆銆?
