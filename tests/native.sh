#!/usr/bin/env bash
# Verify each replacement separately, then compare direct and stock replays.
set -eu
cd "$(dirname "$0")/.."
ROM="roms/Dune-The-Battle-for-Arrakis_Genesis_EN/Dune - The Battle for Arrakis (E).bin"
REC=data/recordings/level1atredis.txt
FRAMES=${FRAMES:-12000}
TMP=$(mktemp -d build/tmp.XXXXXX)
trap 'rm -rf "$TMP"' EXIT
export DB4A_WIDE=320 DB4A_MOUSE=0 DB4A_SKIPINTRO=0 DB4A_PLACE_SCROLL=1

echo "-- signed division, aliasing, deadline and interrupt tests"
DB4A_NATIVE=check ./build/test_native 2>"$TMP/edges"
grep -q 'PC 01108A calls=54 mismatched=0 internal_deadlines=0$' "$TMP/edges"
for fault in exit flag ram cycles control; do
    DB4A_NATIVE=check ./build/test_native "$fault" 2>"$TMP/$fault"
    grep -q 'PC 01108A calls=1 mismatched=1 ' "$TMP/$fault"
done
if DB4A_NATIVE=check ./build/test_native device 2>"$TMP/device"; then
    echo "  FAIL: device write allowed during a speculative call"; exit 1
fi
grep -q 'forbidden device access' "$TMP/device"

echo "-- RAM differences with writes on only one side"
for fault in byte word view clear missing cross sparse alias other disjoint; do
    for mode in check check-full; do
        DB4A_NATIVE="$mode" ./build/test_native "ram-$fault" 2>"$TMP/$mode"
        grep -Eq 'mismatch: [1-9][0-9]* RAM bytes,' "$TMP/$mode"
    done
    cmp "$TMP/check" "$TMP/check-full"
done

echo "-- single-execution I/O and deliberate bus faults"
for mode in check check-full; do
    DB4A_NATIVE="$mode" ./build/test_native bus-dirty 2>"$TMP/$mode"
    grep -q 'bus events differ 2 RAM bytes, first FF3FFF' "$TMP/$mode"
done
cmp "$TMP/check" "$TMP/check-full"
DB4A_NATIVE=check ./build/test_native bus-ok 2>"$TMP/bus"
grep -q '2 calls checked, 0 mismatched' "$TMP/bus"
for fault in time mask address width missing value extra ram sr read; do
    DB4A_NATIVE=check ./build/test_native "bus-$fault" 2>"$TMP/bus-$fault"
    grep -q 'mismatch: bus events differ$' "$TMP/bus-$fault"
    grep -q '2 calls checked, 1 mismatched' "$TMP/bus-$fault"
done

echo "-- the UNIT diagnostic runs once and traps at the original instruction"
for fault in ok skip pc; do
    DB4A_NATIVE=check ./build/test_native "illegal-$fault" 2>"$TMP/illegal"
    test "$(grep -c '^\[trap\] illegal @ 004804$' "$TMP/illegal")" = 1
    test "$(grep -c '^\[trap\]' "$TMP/illegal")" = 1
    if [ "$fault" != ok ]; then grep -q 'mismatch: bus events differ$' "$TMP/illegal"; fi
done

check_counts() {
    grep -Eq '^\[native\] PC 00706C calls=[1-9][0-9]* mismatched=0 internal_deadlines=0$' "$1" &&
    grep -Eq '^\[native\] PC 01108A calls=[1-9][0-9]* mismatched=0 internal_deadlines=0$' "$1" &&
    grep -Eq '^\[native\] PC 016F38 calls=[1-9][0-9]* mismatched=0 internal_deadlines=0$' "$1" &&
    grep -Eq '^\[native\] PC 0171CC calls=[1-9][0-9]* mismatched=0 internal_deadlines=0$' "$1" &&
    grep -Eq '^\[native\] PC 04500C calls=[1-9][0-9]* mismatched=0 internal_deadlines=0$' "$1" &&
    grep -Eq '^\[native\] PC 045262 calls=[1-9][0-9]* mismatched=0 internal_deadlines=0$' "$1" &&
    grep -Eq '^\[native\] [1-9][0-9]* calls checked, 0 mismatched$' "$1"
}
if check_counts "$TMP/edges"; then
    echo "  FAIL: zero cursor coverage accepted"; exit 1
fi

echo "-- per-call equivalence, $FRAMES frames of the recorded mission"
export DB4A_REPLAY=$REC
DB4A_NATIVE=check ./build/db4a "$ROM" "$FRAMES" >"$TMP/run" 2>"$TMP/err"
if ! check_counts "$TMP/err" || ! grep -q 'invariants        : all clean' "$TMP/run"; then
    head -30 "$TMP/err"; exit 1
fi
grep -E '^\[native\] (PC (00706C|01108A|016F38|0171CC|04500C|045262|011152|0113AC|044C78|0447E2|0452C2|044C44|0110A6|0110D8|043D60|044E04) |[0-9]+ calls)' "$TMP/err"
if [ "$FRAMES" = 95000 ]; then
    grep -q 'PC 01108A calls=14461 ' "$TMP/err"
    grep -q 'PC 016F38 calls=745331 ' "$TMP/err"
    grep -q 'PC 0171CC calls=166654 ' "$TMP/err"
    # UNIT[13] also has four direct calls from UNIT[17].
    for pair in 04500C=80310 045262=80310 01110C=2639 0113AC=9442 011358=20 \
                0447E2=14127 044C44=38 0452C2=4051 04526C=3639 047BCC=92 \
                0110A6=2949 0110D8=4 000E42=14605 044E04=2325 043D60=2283 \
                048F00=2283 04730C=2283 01072C=2283 047166=40 010688=106 \
                045A16=3779 0112C4=23 011292=8 0111E6=3 01118A=8 044C78=10776 011152=12205 \
                0457C2=1244 045A9C=1125 045CD8=1072 0057E6=46688 \
                044D7E=1276 047D18=69 00556A=521 023CCC=8 023DF2=14829 \
                023E04=1497 048EB4=71 00FA0E=162 04321C=49964 043246=955931 \
                011212=5 0459D8=37 045EF2=32 00C65E=385 00C7CC=23 00D068=163 \
                00EF22=173 02291E=1260086 00D012=11 045A8A=221 04870A=233 019FFE=742 \
                02E544=100 02E67C=100 02069E=100 0206AE=652 02E080=53 02E406=668 \
                02EB66=4 0436A0=760 044358=28 044380=60 04442A=57 044D2E=1 \
                044F2E=7 044F78=8 044F92=6 047F44=2874 004362=7142 0112F2=49 \
                0445EE=28 045808=26 045D6E=5 045B6A=1 046F68=34 \
                0043D6=69 048534=31 04875A=4 00C6C0=7 00C818=30 043D80=3 \
                00D1EA=2 00D4C8=2 005DCC=2 009A08=6 \
                043FE0=1 020654=14 020664=37 04869C=8 \
                049B42=16840 049B18=13456 049BFC=13456 049B4C=30296 049B1E=26912 \
                005624=4130 049CD4=786 049DB0=464 049EE0=709 \
                0476AE=794 019AD8=794 011720=709 01175E=709 01179A=6061 01162E=3189 \
                019A8C=1920 019B48=22137 019E0C=17446 019FDA=153686 \
                019D34=53205 019DB8=59810 019E0A=40671 \
                01152A=1057 012A8C=5331 012AAE=221 012D5A=208 012E62=208 \
                00BB1A=2 02295A=12126 02297A=48504 023260=7779 02344C=11241 \
                02058A=689 020608=2 0207DC=656 02DE7A=5565 02DE9E=22657 \
                047A5A=16918 04900E=664 049136=28 01A518=122 01A6EC=172 \
                01A6EE=342 01A9A8=312 01AADC=1430 01A146=56 01A4B2=52 \
                0108CE=37 04834A=623 043326=1025 0434FC=656 0468B2=990 \
                04706A=702 00B394=687 00950C=1469 009594=446793 \
                009660=656 009666=1429 009678=17260 \
                01220C=447109 00AEDA=686 00AF56=395 00AF64=16 \
                00AE58=13 00B064=2 00B1C2=48378 00B224=48378 \
                00B2BA=134 001000=1568 001088=50913 00131E=18 \
                001360=1430 00038E=28117 0003E6=13 000FD4=78400 \
                000FDA=343204430 000FE4=998 000FEE=3590108 0014B0=153563 \
                0014E2=3407 00150C=153568 001520=153563 00152A=5 \
                001556=31410 001624=5 001664=1897 005EDE=2310 \
                005EE2=2714 005F9A=1549 00607A=1549 006084=1165 \
                00A7D8=1835 00A806=17 00A8DE=31 02DD1E=1871 \
                00A934=642 00AA02=1023 00AC2E=314 02365C=314 \
                043672=212 00F8D6=314 00F59E=2 010CDC=4 \
                046BA6=1023 046C20=372 046D24=28 046DDC=18 \
                046E94=50 \
                004B34=47979 004C58=56099 004C6E=2 0204E4=28 \
                020736=19 01048C=178 0235DE=6 00FA28=14 \
                00F71A=2 00DE04=19 00BA52=19 \
                004E6E=2 004F7C=2 00504A=48146 005064=48146 \
                005124=48018 00541A=1488576 00548E=1488576 0054E4=8 \
                005518=50046 01A7FA=67 \
                048802=8 048862=8 0488B2=8 04893A=8 \
                04897C=8 \
                01ACC4=1 01AC18=1 01AD40=78 \
                00F0FC=559 00F172=2053 00F2F6=2572 00F31A=4914 \
                00F482=559 011E78=21 0049D0=42 0049E8=42 \
                02038C=83 0203B4=1 0203DC=43 \
                00B906=28 00B750=134 01086C=19 010A98=15 \
                010BA2=14 \
                00F4BE=15 0103A6=116 \
                00FE58=1199 00FEC8=834 00FED8=15846 0101D0=362 \
                0102D6=723 01039C=1199 \
                00FA84=409 00E580=28 00E6CC=28 00EB9C=11 \
                00ED34=11 00ED9C=11 \
                005DE6=33794 00A786=48 047E94=446414 047FBA=299425 \
                04607C=8004 0047A6=317 046860=7373 0466D2=317 \
                043784=48378 04384E=877209 04393A=877209 043AF2=877209 \
                043B90=2941 043C22=730288 043CE2=48378 \
                000C32=4049 000C98=7659635 000CC0=8174413 000CD8=21 \
                000D20=1 0007D2=125 00082E=94752 000856=28384 \
                00087C=6533 000952=2796831 0008FC=28384 006712=50038 \
                006774=4953762 006804=59 0068A4=62 \
                0017F4=94778 001818=53238 00184A=1136 001856=94778 \
                009A2E=20175 009A32=22995 009A36=5 009A62=3 \
                00B3E0=7020 00B4A4=5 00DEA0=156888 00DEEC=1159 \
                00DFB0=37074 0047D2=159792 00D656=156888 00D77A=23464 \
                00D7FE=124 00DB1A=156888 00DB74=15842 00DC08=7020 \
                00DC36=156888 00DD66=22995 \
                0234FC=1186 023568=825 023598=6716 01AD6C=4 \
                00BCD8=24364 00BCFE=1653 00BD44=8608 00BD5C=831 \
                00BD94=156888 00BEC0=156888 00C054=10687 00C104=10687 \
                00C232=824 00C298=35 00C3B4=10687 00C4DC=10687 \
                00C53A=1186 00C556=156888 00C574=4413 00C586=4413 \
                00C598=4413 00C5F0=156888 00C644=24364 \
                000EC0=108679 000EE2=217358 000F0A=217358 000F78=2558 \
                004500=1026 004562=101574 00B540=419 017B68=631 \
                017BA0=2 017BD6=1 017C32=630 0245EE=716 \
                0246E0=710 024724=1493 02474E=752 0247E8=113468 \
                024812=181 02489C=22 024900=352 \
                005E26=50038 007468=2979 007504=2979 0075B0=2018 \
                00764E=2018 0076FC=9994 007718=1902 007770=2028 \
                00781C=2080 007874=1956 0078CC=99644 0079CA=49822 \
                00608E=504 006092=504 0060A4=65 0060C8=65 \
                00611C=1300 00616C=504 00617A=687 0061E6=687 \
                0062E6=25 006302=372 006410=372 0064D2=504 \
                00653C=152 006624=152 0066F4=504 006D0C=49534 \
                006D22=6189 006D44=6189 006D98=123780 006DF8=49212 \
                006E02=49212 006E6E=49212 006EE0=3480 006F90=3480 \
                006FFE=49208 00706C=49212 007092=2497 0070F4=49212 \
                007146=1782 0071AC=49212 0071E0=49212 0071F2=106 \
                007202=49534 007216=49534 \
                02E444=12002 02E492=14596 02E4B8=1832 02E4C8=1832 \
                0432D2=169 048060=168 048102=2 04823A=2 \
                048300=2 010594=168 02375C=12002 02377E=56 \
                0237A2=5 0237C2=819 0237DE=84 023810=819 \
                02382C=28 0238AC=84 023A74=12002 023ACC=36006 \
                023C16=168 023C64=36006 023C84=15 023CC0=12002 \
                004664=48379 00466E=35066 004672=48379 00467E=1 \
                004684=48379 00469C=48379 004C88=48019 004C96=48018 \
                004CAE=48019 004CBE=462 004CC8=11 004D16=47510 \
                004D20=13 004D46=58777 004DA0=58777 004DA8=47974 \
                004DC2=2 004DE4=39399 004DF6=78 004E00=39321 \
                00E260=48018 00E26C=48018 00E27A=19 00E286=8 \
                00E2B0=8 00E324=8 00E338=8 00E378=8 \
                00E38A=8 00E3CE=8 00E406=11 00E418=11 \
                00E420=11 00E468=1 00E4BE=1 00E4DE=1 \
                00E4E4=11 00E500=3 00E516=3 00E524=11 \
                00E548=47999 00E576=48018 027382=11 048D24=15 \
                048D62=16 048D7C=15 \
                0096AC=3199 0096C6=39913 0096E4=231 009706=231 \
                00976E=334 00978A=76 00978E=71 009792=68 \
                009796=119 009804=334 009826=1336 009838=334 \
                009856=1941 00987C=103 0098DC=39913 009914=29 \
                009942=36319 00997A=5 009B80=8108 009BAA=8521 \
                009C2A=2 009CDC=48023 012144=1941 0121FE=1941 \
                0294BE=48021 0294EA=39180 029694=36314 0296A2=1941 \
                029702=1941 029880=2866 029904=8841 029956=733 \
                0299DC=48021 \
                004590=24 0045C0=4 0045C8=20 004B24=11 \
                00A74E=2 00A754=2 0293C4=11 029458=11 \
                02948E=11 0294B8=11 028D7A=6 028DE4=6 \
                028DF6=6 028EBC=1734 028EFC=90 028F2C=6 \
                028F38=6 028FF6=6 029052=6 0293AE=6 \
                0293BC=6 \
                027B4C=48018 027B68=47977 027B70=47966 027B78=47966 \
                027B7C=41 027C62=3 027D38=6 027D92=11 \
                027DC8=11 027E0E=11 027EE4=21 027F32=8 \
                028190=8 0281D2=8 02825C=13 028274=13 \
                02832E=30 02838E=11 028462=6 0284F0=11 \
                028596=47966 0285E6=462 028622=462 028672=38679 \
                0286E0=38679 0286FE=8825 028750=720 0287C4=8567 \
                0287CE=48018 \
                0047E8=1 0047F0=1 0491C2=4281 04935C=4281 \
                0493C0=4283 04944C=4278 0495A0=4278 0496C4=4278 \
                0497AE=12261 049898=13471 04994C=4281 049978=4278 \
                0499BE=13456 0499DC=13456 049A34=4278 049A40=27 \
                049A58=11 049ACC=4 0099A8=42150 0099E8=42150 \
                00A5D6=4243 00A610=2587 00A628=4243 00A62E=40201 \
                00A644=128 011F34=48224 011F50=6068 011F94=42150 \
                012008=4243 01206A=4243 0120F0=4243 01212A=1061 \
                012138=48224 \
                0046A4=4 0046D8=6 00470E=6 004A30=6 \
                004A6C=9 004AA2=6 004AAE=3 016078=3 \
                016D30=3 016D68=3 016D7E=3 016E26=3 \
                016E58=3 016E70=3 00041C=10 00047A=9 \
                000496=1 0004E8=19 000522=383135 000536=10 \
                000628=34 000650=1122 000696=181 0006C8=22 \
                0006EC=5504 00074E=92 000782=22 000A8C=34 \
                000A96=19 000F56=93 000FA2=2 004304=5 \
                004308=3 004320=12 004330=26 00433C=70845 \
                004342=21 004352=7 004372=9 0043A2=12 \
                0043C2=3 0043F2=41105 004430=1 004448=2 \
                0044A2=2 0045DE=2 0045FC=2 004612=4 \
                004716=45 00474C=1 004764=7 004792=19 \
                0049BE=1 \
                00B7FE=3 0227B4=3 02DE28=3 04313C=3 \
                0126C8=2 016BA4=1 016BEA=1 016CF8=1 \
                0229B4=167 022A28=2 022AAE=48019 022AC4=167 \
                022AF0=2 022B3C=1 022C88=1 022CAA=166 \
                022CBC=48018 0124D8=1 01253A=48019 01255E=48019 \
                012564=48019 0125DE=1 012634=48018 01265A=12002 \
                012662=12002 01266A=12002 012672=12002 01267C=48018 \
                012682=48018 0126A8=48019 0126B4=48018 \
                000200=1 000238=24 000250=38 00025C=16384 \
                0017A4=1 000D84=1 002928=1 00293C=524032 \
                002948=1 00282A=1 001864=1 00189A=198 \
                0018B8=693 0041DC=1 0C7D0E=20 0C7D40=12 \
                0C7D66=15 0C7DB2=6 0C7DEC=3626 0C7E22=27 \
                0C7E58=2 0C7E70=1 0C7E82=30 0C7E9E=1 \
                009D06=2 009D74=32 0128AA=1 012912=305 \
                012992=1 0129FA=39896 012A16=39896 \
                023F5C=44 023FA0=4 023FE8=1848 024022=1848 \
                02427E=959 0242DE=83368 0242E6=20912 02430C=83368 \
                02435A=14 024398=1112 024426=4 024484=4 \
                0244C8=200 0245D4=5 024916=2 02494E=18 \
                0249F0=2 024A72=4 024AEE=36 024B0C=57264 \
                0256AA=2 02572C=224 02596C=4 025A94=36 \
                025AFE=13 025B8C=13 025BB4=3 025DAE=2 \
                025ECA=4 025F24=4 026004=4 0260B8=4 \
                0264C6=2 \
                001736=2 026108=2 02617A=2 026192=2 \
                026248=2 0262EA=1 026338=28 026378=2 \
                026454=2 0264B8=2 \
                01F340=1 01F342=1 01F390=1 01F3E6=2 \
                01F432=2 01F4FC=2 01F512=1 01F622=18346 \
                01F766=22 01F77A=5 01F79C=14 01F7BE=3 \
                01F804=18346 01F9D6=4 01FA6A=18346 01FA96=2582 \
                01FAE4=4 01FAEA=15756 01FB22=13 01FB8E=4 \
                01FB98=4 01FBB6=4 01FC36=13 \
                004808=15 004896=3840 0048BC=1 004930=15 \
                026B86=1 026C38=1 026C46=1 00B572=2 \
                02694E=1 026980=2 0269CC=204 026A38=360 \
                026A60=2 026A96=1 026B72=1 \
                004AD2=2 0059DA=4 005B28=4096 005B48=4096 \
                00962C=2 00A41E=8 01B1D4=2 01B220=2048 \
                01B264=8192 00B790=2 02282A=10 0228BC=4 \
                02DEFE=4 02DFB4=4 04318E=2 016098=2 \
                01620C=89 016418=18 016500=3 0165AC=4 \
                016650=4 0166CA=35 016856=17 0264F4=2 \
                02653C=2 026578=2 0265A8=8192 02687A=2 \
                019A4E=2 01FE14=4 \
                007E30=17 007E8E=6 007F4A=288 007F6E=6 \
                007F8C=449 00808A=17 00809C=6 0081C8=6 \
                00821A=6 008276=6 008302=17 008404=306 \
                008462=198 0084C8=31 008592=198 0085BE=76032 \
                0085C2=20592 0085C4=76032 0085EA=204 008872=6 \
                020060=6 0276E8=17 0287D8=6 028872=204 \
                02894E=204 \
                026C64=1 026CE4=1 026D38=165 026DAE=3 \
                026DEA=155 026E36=1 026F06=1 026F94=6 \
                027022=2 0270EA=3 02711C=1 027142=897 \
                02718E=1 0271DE=1 \
                004208=26 01FF62=4 02DC98=1 02DCE8=1 \
                017D4E=1 017D88=2048 017A1C=1 017A5A=1 \
                017A88=1 017A9A=1 00931C=1 009334=1 \
                017414=1 0178C8=1 017A0E=1; do
        grep -q "PC ${pair%=*} calls=${pair#*=} mismatched=0 internal_deadlines=0$" "$TMP/err" ||
            { echo "  FAIL: expected UNIT counts for $pair"; exit 1; }
    done
elif [ "$FRAMES" = 12000 ]; then
    grep -q 'PC 00706C calls=9093 ' "$TMP/err"
    grep -q 'PC 016F38 calls=74447 ' "$TMP/err"
fi

echo "-- direct native and stock RAM and framebuffers"
shots=6000,12000
length=12100
if [ "$FRAMES" = 95000 ]; then
    shots=6000,12000,18000,45000,94000
    length=95000
fi
for mode in 0 1; do
    DB4A_NATIVE=$mode DB4A_SHOTS=$shots DB4A_RAMDUMP=1 DB4A_PPM="$TMP/$mode" \
        ./build/db4a "$ROM" "$length" >"$TMP/$mode.log" 2>"$TMP/$mode.err"
    grep -q 'invariants        : all clean' "$TMP/$mode.log"
done
for f in ${shots//,/ }; do
    for ext in ram ppm; do
        cmp "$TMP/0.$f.$ext" "$TMP/1.$f.$ext"
    done
    echo "  frame $f identical"
done
echo "native overrides verified"
