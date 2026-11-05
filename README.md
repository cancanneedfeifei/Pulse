# Pulse

**Windows 妗岄潰纭欢瀹炴椂鐩戞帶杞欢** 鈥?娣辫壊銆佸厠鍒躲€佸彧璇昏娴嬨€?
涓€鐪肩湅娓?CPU / GPU / 鍐呭瓨 / 纭洏 / 缃戠粶 / 鐢垫簮鐨勫疄鏃剁姸鎬侊紱姣忎釜纭欢閮芥湁鐙珛璇︽儏椤点€傝兘璇诲埌灏辩粰鐪熷疄鏁板瓧锛岃涓嶅埌灏辨槑纭樉绀?`N/A`銆?
---

## 褰撳墠鐘舵€?
> **Phase 1A 宸插畬鎴愶紙寰呯敤鎴烽獙鏀讹級锛氶」鐩彲閰嶇疆銆佸彲鏋勫缓銆佸彲鍚姩绌虹獥鍙ｃ€侾hase 1B 灏氭湭寮€濮嬨€?*

| 闃舵 | 涓婚 | 鐘舵€?|
|---|---|---|
| Phase 0 | 椤圭洰鍒濆鍖栵細瑙勮寖銆佹灦鏋勩€侀渶姹傘€佽矾绾?| 鉁?宸插畬鎴?|
| Phase 1A | Foundation锛氭瀯寤洪鏋?+ 鏈€灏忎富绐楀彛 | 鉁?宸插畬鎴愶紙寰呴獙鏀讹級 |
| Phase 1B | UI锛歋idebar / TopBar / Overview / 璇︽儏椤?/ 鍥捐〃 | 猬?鏈紑濮?|
| Phase 2 | CPU & Memory Monitoring | 猬?|
| Phase 3 | GPU Monitoring | 猬?|
| Phase 4 | Storage & Network Monitoring | 猬?|
| Phase 5 | Power Monitoring | 猬?|

### 宸插疄鐜板姛鑳?
- CMake 宸ョ▼锛圡inGW-w64 GCC 13.1.0 + Ninja 1.12.1 + Qt 6.12.0 Widgets锛夛紝`mingw-debug` / `mingw-release` 鍙岄璁俱€?- 鏈€灏忎富绐楀彛 `pulse::ui::MainWindow`锛氭爣棰?`Pulse`锛?280脳720锛堟渶灏?960脳600锛夛紝灞呬腑 `PULSE` 鍗犱綅鏂囧瓧銆?- 鍙甯稿惎鍔ㄤ笌鍏抽棴锛汥ebug 涓烘帶鍒跺彴瀛愮郴缁燂紝Release 涓?GUI 瀛愮郴缁燂紙涓嶅脊鎺у埗鍙帮級銆?- 鏋勫缓鏈熷伐鍏烽摼鏍￠獙锛氭嫆缁?MSVC 涓庨潪 GCC 13.x銆?
**灏氭湭瀹炵幇**锛氫晶杈瑰鑸€侀《閮ㄦ爮銆佷换浣曢〉闈€佷换浣曞浘琛ㄣ€佷换浣曚富棰?/ QSS銆佷换浣曠‖浠舵暟鎹噰闆嗐€?
### 鍚庣画璁″垝锛堟寜闃舵浜や粯锛?
| 闃舵 | 鍔熻兘 |
|---|---|
| Phase 1B | 椤堕儴鐘舵€佹爮銆佸乏渚у鑸€丱verview 浠〃鐩樸€? 涓‖浠惰鎯呴〉銆丼ettings銆丮etricCard / ChartWidget 缁勪欢銆佸崱鐗囪烦杞€佷富棰樹笌 QSS |
| Phase 2 | CPU 浣跨敤鐜?/ 鍨嬪彿 / 鏍稿績鏁?/ 绾跨▼鏁?/ 棰戠巼锛涘唴瀛樻€婚噺 / 宸茬敤 / 鍙敤 / 浣跨敤鐜囷紱鐪熷疄鏁版嵁鎺ュ叆 Overview 涓庤鎯呴〉 |
| Phase 3 | GPU 鍨嬪彿 / 浣跨敤鐜?/ 娓╁害 / 鏄惧瓨 / 棰戠巼 / 鍔熻€?/ 椋庢墖锛堟敮鎸佹椂锛?|
| Phase 4 | 纭洏鍨嬪彿 / 绫诲瀷 / 瀹归噺 / 璇诲啓閫熷害 / 娓╁害 / SMART锛涚綉缁滀笂涓嬭閫熺巼 / 绱娴侀噺 / 杩炴帴鐘舵€?|
| Phase 5 | 鐢垫睜鐢甸噺 / 鍏呯數鐘舵€?/ 澶栨帴鐢垫簮 / 鍔熺巼 / 鍋ュ悍搴︼紙鏀寔鏃讹級 |

---

## 椤甸潰缁撴瀯

```text
椤堕儴鐘舵€佹爮锛歅ULSE 路 鏈哄櫒鍚?绯荤粺鐗堟湰 路 閲囨牱鐘舵€?路 鏃堕棿
鈹屸攢鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹攢鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹?鈹?OVERVIEW   鈹? Overview 鍏ㄥ眬浠〃鐩?                     鈹?鈹?CPU        鈹? 鈹?CPU / GPU / Memory 鏍稿績鐘舵€佸崱          鈹?鈹?GPU        鈹? 鈹?Network 澶у崱锛堝疄鏃舵祦閲?+ 瓒嬪娍鍥撅級       鈹?鈹?MEMORY     鈹? 鈹?Storage / Power 绱у噾鎽樿               鈹?鈹?STORAGE    鈹? 鐐瑰嚮鍗＄墖 鈫?瀵瑰簲璇︽儏椤?                    鈹?鈹?NETWORK    鈹?                                         鈹?鈹?POWER      鈹? 姣忎釜璇︽儏椤碉細澶ф暟鍊?+ 鍘嗗彶鏇茬嚎 + 鏄庣粏       鈹?鈹?SETTINGS   鈹?                                         鈹?鈹斺攢鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹粹攢鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹€鈹?```

---

## 鎶€鏈爤

| 椤?| 閫夊瀷 |
|---|---|
| 璇█ | C++20 |
| 妗嗘灦 | Qt 6.12.0锛圦t Widgets锛?|
| 鏍峰紡 / 缁樺浘 | QSS + QPainter |
| 鏋勫缓 | CMake 3.30.5 + Ninja 1.12.1 |
| 缂栬瘧鍣?| MinGW-w64 GCC 13.1.0 |
| IDE | VS Code |
| 骞冲彴 | Windows 10 / 11 x64 |

涓嶄娇鐢?MSVC銆丵ML銆丵t Charts銆佹暟鎹簱鎴栦换浣?Web 鍓嶇鎶€鏈€?
---

## 鐜瑕佹眰

| 缁勪欢 | 璺緞 | 鐗堟湰 |
|---|---|---|
| Qt | `D:/Qt/6.12.0/mingw_64` | 6.12.0 |
| MinGW | `D:/Qt/Tools/mingw1310_64` | 13.1.0 |
| CMake | `D:/Qt/Tools/CMake_64/bin/cmake.exe` | 3.30.5 |
| Ninja | `D:/Qt/Tools/Ninja/ninja.exe` | 1.12.1 |

**PATH 蹇呴』鍖呭惈**锛堝惁鍒欑紪璇戜細闈欓粯澶辫触锛夛細

```powershell
$env:PATH = 'D:\Qt\Tools\mingw1310_64\bin;D:\Qt\6.12.0\mingw_64\bin;' + $env:PATH
```

---

## 鏋勫缓涓庤繍琛?
```powershell
$env:PATH = 'D:\Qt\Tools\mingw1310_64\bin;D:\Qt\6.12.0\mingw_64\bin;' + $env:PATH
$cmake = 'D:\Qt\Tools\CMake_64\bin\cmake.exe'

& $cmake --preset mingw-debug          # 閰嶇疆
& $cmake --build --preset mingw-debug  # 鏋勫缓
& $cmake --build --preset mingw-release
D:\PulseBuild\mingw-debug\bin\Pulse.exe   # 杩愯
```

> **鏋勫缓杈撳嚭鍦?`D:/PulseBuild/<preset>/`锛屼笉鍦ㄤ粨搴撳唴銆?*
> 婧愮爜璺緞鍚腑鏂囷紙`D:\Agent椤圭洰寮€鍙慭Pulse`锛夛紝Qt 鐨?`moc` 鏃犳硶鍚戦潪 ASCII 璺緞鍐欐枃浠讹紝璇﹁ [docs/DEVELOPMENT.md 搂9.3](docs/DEVELOPMENT.md)銆?
璇︾粏姝ラ銆乂S Code 閰嶇疆銆佹帓閿欒 [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md)銆?
---

## 鐩綍缁撴瀯

```text
Pulse/
鈹溾攢鈹€ WORKFLOW_RULES.md      # Agent 鎺堟潈绾у埆涓庡仠姝㈡満鍒讹紙姣忔浠诲姟鍓嶅繀璇伙級
鈹溾攢鈹€ AGENTS.md              # 鎶€鏈紑鍙戝崗璁紙鎶€鏈爤銆佹灦鏋勩€佸懡鍚嶃€丏oD锛?鈹溾攢鈹€ README.md
鈹溾攢鈹€ CMakeLists.txt         # 椤跺眰鏋勫缓鍏ュ彛锛圕++20 / Qt6 Widgets / 宸ュ叿閾炬牎楠岋級
鈹溾攢鈹€ CMakePresets.json      # mingw-debug / mingw-release
鈹溾攢鈹€ cmake/
鈹?  鈹斺攢鈹€ PulseToolchainCheck.cmake   # 鎷掔粷 MSVC / 闈?GCC 13.x
鈹溾攢鈹€ docs/
鈹?  鈹溾攢鈹€ PROJECT.md         # 浜у搧瀹氫綅銆侀〉闈俊鎭灦鏋勩€佸姛鑳借寖鍥?鈹?  鈹溾攢鈹€ REQUIREMENTS.md    # 鍙獙鏀剁殑闇€姹傛潯鐩紙FR / DA / UI / NF锛?鈹?  鈹溾攢鈹€ ARCHITECTURE.md    # 鍒嗗眰銆佹暟鎹ā鍨嬨€佹暟鎹祦銆佺嚎绋嬫ā鍨?鈹?  鈹斺攢鈹€ DEVELOPMENT.md     # Phase 璺嚎銆侀樁娈甸棬绂併€佹瀯寤恒€佹祴璇曘€佹帓閿?鈹溾攢鈹€ src/
鈹?  鈹溾攢鈹€ main.cpp           # 鍒涘缓 MainWindow 骞惰繘鍏ヤ簨浠跺惊鐜?鈹?  鈹溾攢鈹€ ui/
鈹?  鈹?  鈹溾攢鈹€ CMakeLists.txt
鈹?  鈹?  鈹斺攢鈹€ mainwindow/    # MainWindow.h / MainWindow.cpp锛圥hase 1A 鏈€灏忕獥鍙ｏ級
鈹?  鈹溾攢鈹€ app/               # 杩涚▼鍏ュ彛涓庤閰嶏紙Phase 1B 璧凤級
鈹?  鈹溾攢鈹€ core/              # 鏁版嵁妯″瀷銆侀噰鏍疯皟搴︺€佺紦瀛橈紙Phase 2 璧凤級
鈹?  鈹溾攢鈹€ platform/          # Windows 鍘熺敓 API 閫傞厤锛圥hase 2 璧凤級
鈹?  鈹斺攢鈹€ hardware/          # 鍘傚晢浼犳劅鍣ㄩ€傞厤锛圥hase 3 璧凤級
鈹溾攢鈹€ resources/             # QSS銆佸浘鏍囥€佸瓧浣擄紙Phase 1B 璧凤級
鈹斺攢鈹€ tests/                 # Qt Test 鍗曞厓娴嬭瘯
```

鏋勫缓杈撳嚭锛歚D:/PulseBuild/<preset>/`锛堜粨搴撳锛屼笉杩涚増鏈簱锛夈€?
---

## 璁捐瑕佺偣

- **缁熶竴鏁版嵁妯″瀷**锛歚SystemSnapshot` 鏄敮涓€鏁版嵁婧愶紝Overview 涓庤鎯呴〉璇诲悓涓€浠藉揩鐓э紝涓嶉噸澶嶉噰闆嗐€?- **绾跨▼闅旂**锛氶噰闆嗗湪鐙珛绾跨▼锛岃法绾跨▼鍙紶涓嶅彲鍙樺揩鐓э紝UI 绾跨▼涓嶅仛纭欢 I/O銆?- **璇氬疄浼樺厛**锛氫簲椤规暟鎹姸鎬侊紙`Loading` / `Available` / `Unavailable` / `Error` / `Stale`锛夛紝涓嶅彲鐢ㄤ竴寰?`N/A`锛岀粷涓嶅～鍏?0 鎴栧亣鏁版嵁銆?- **鍘熺敓浼樺厛**锛歅DH / DXGI / IP Helper 绛?Windows API锛涘巶鍟?SDK 杩愯鏃跺姩鎬佸姞杞斤紝缂哄け鍗抽檷绾с€?- **鍙**锛氫笉鏀圭郴缁熻缃€佷笉瑁呴┍鍔ㄣ€佷笉鑱旂綉銆佷笉涓婃姤銆?
---

## 鏂囨。

| 鏂囨。 | 鍐呭 |
|---|---|
| [WORKFLOW_RULES.md](WORKFLOW_RULES.md) | Agent 鎺堟潈绾у埆锛圠0鈥揕3锛夈€佸己鍒跺仠姝㈡満鍒躲€佷唬鐮佷慨鏀硅竟鐣屻€佹涔夊鐞?|
| [AGENTS.md](AGENTS.md) | 鎶€鏈爤閿佸畾銆佺姝簨椤广€佹灦鏋勪笌绾跨▼瑙勫垯銆佸懡鍚嶈鑼冦€佸畬鎴愬畾涔?|
| [docs/PROJECT.md](docs/PROJECT.md) | 浜у搧瀹氫綅銆佺洰鏍囩敤鎴枫€侀〉闈俊鎭灦鏋勩€佸姛鑳借寖鍥淬€佹殏涓嶅紑鍙戦」 |
| [docs/REQUIREMENTS.md](docs/REQUIREMENTS.md) | 鍔熻兘 / 鏁版嵁鍙敤鎬?/ UI / 闈炲姛鑳介渶姹備笌楠屾敹鍙ｅ緞 |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | 绯荤粺鏋舵瀯銆佹ā鍧楄亴璐ｃ€佹暟鎹ā鍨嬨€佹暟鎹祦銆佺嚎绋嬫ā鍨?|
| [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md) | Phase 1鈥? 璺嚎涓庨獙鏀躲€佺幆澧冦€佹瀯寤恒€佹祴璇曘€佹帓閿?|
| [docs/UI_DESIGN.md](docs/UI_DESIGN.md) | 鐣岄潰甯冨眬銆佽璁?token銆佺粍浠惰鑼冿紙Phase 1B 鍐荤粨鐗堬級 |
| [docs/PLAN_1B.md](docs/PLAN_1B.md) | Phase 1B 瀹炴柦璁″垝涓庝换鍔″垎瑙?|

---

## 璁稿彲

寰呭畾锛圱BD锛夈€?
