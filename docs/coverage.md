# What the C was compared with
Made by `make test` on 2026-12-24. "altered" states included; "changed" = the call changed memory at all.

## Instructions of the ROM that ran in comparisons without a difference
```
22137 instructions known; 21076 ran in calls that agreed, 21930 there or in whole games that agreed, 207 never; 80 ran that the disassembly does not know
 0:A313-A314(1) 0:A91D-A91F(1) 0:AAC8-AAC9(1) 0:AE69-AE7D(9) 0:B9D8-B9DC(2) 0:BD4E-BD51(1) 0:BD69-BD6D(2) 1:CA89-CA8A(1) 1:CAE6-CAE7(1) 1:CDF1-CDF3(1) 1:D0D9-D0DA(1) 1:D349-D34B(1) 1:D835-D836(1) 1:D95A-D95F(2) 1:DA3F-DA42(2) 1:DE0C-DE0E(1) 2:B2A3-B2C0(11) 2:BE37-BE3B(2) 2:BF28-BF29(1) 3:C272-C274(1) 3:C6F7-C6FA(2) 4:A006-A009(1) 4:A06B-A06C(1) 4:A0BB-A0FC(33) 4:B294-B298(2) 5:C5E8-C5E9(1) 5:C885-C88B(4) 5:D0F2-D0FD(4) 5:D65E-D660(1) 5:D6D3-D6D5(1) 5:D81E-D820(1) 5:DA3A-DA47(5) 6:A000-A003(1) 6:A015-A01B(2) 6:A045-A046(1) 6:A7BA-A7CC(7) 6:A82F-A835(2) 6:A944-A947(2) 6:AA1C-AA30(9) 6:ABE6-ABF4(6) 6:AC75-ACA0(17) 6:AEB9-AEBF(2) 6:AEE1-AEE9(3) 6:AF2F-AF37(3) 6:AF6A-AF98(21) 6:AFB8-AFCA(7) 7:D5E1-D5E2(1) 7:D6D7-D6DC(2) E:8B5A-8B5C(1) E:8B71-8B75(2) E:914B-914E(1) F:E1D6-E1DB(2) F:E222-E223(1) F:E2EB-E2F3(5) F:E444-E448(3) F:E514-E516(1) F:EF1F-EF28(4) F:F0D8-F0DB(1) F:F883-F885(1)
```

## Whole games on the C alone
```
twin seed 1: 24000 frames, 23527 compared, 0 differ; 499 frames inside longer work (0 of speech), 30838 line interrupts, 1 overruns, 42 with stack bytes under $190; 169993 writes to the sound unit
twin seed 2: 24000 frames, 23213 compared, 0 differ; 991 frames inside longer work (0 of speech), 25495 line interrupts, 4 overruns, 75 with stack bytes under $190; 165519 writes to the sound unit
twin seed 3: 24000 frames, 23219 compared, 0 differ; 976 frames inside longer work (0 of speech), 21691 line interrupts, 4 overruns, 95 with stack bytes under $190; 163966 writes to the sound unit
twin seed 4: 24000 frames, 22660 compared, 0 differ; 1520 frames inside longer work (0 of speech), 24095 line interrupts, 46 overruns, 36 with stack bytes under $190; 221648 writes to the sound unit
twin seed 5: 24000 frames, 23540 compared, 0 differ; 485 frames inside longer work (0 of speech), 29351 line interrupts, 0 overruns, 1 with stack bytes under $190; 194546 writes to the sound unit
twin seed 6: 24000 frames, 23531 compared, 0 differ; 507 frames inside longer work (0 of speech), 30619 line interrupts, 0 overruns, 20 with stack bytes under $190; 155677 writes to the sound unit
twin seed 7: 24000 frames, 23388 compared, 0 differ; 602 frames inside longer work (0 of speech), 32906 line interrupts, 73 overruns, 2 with stack bytes under $190; 181777 writes to the sound unit
twin seed 8: 24000 frames, 23461 compared, 0 differ; 485 frames inside longer work (0 of speech), 25235 line interrupts, 77 overruns, 4 with stack bytes under $190; 188262 writes to the sound unit
twin seed 9: 24000 frames, 23526 compared, 0 differ; 497 frames inside longer work (0 of speech), 32880 line interrupts, 1 overruns, 55 with stack bytes under $190; 169975 writes to the sound unit
twin seed 10: 24000 frames, 23230 compared, 0 differ; 948 frames inside longer work (0 of speech), 28502 line interrupts, 4 overruns, 118 with stack bytes under $190; 161080 writes to the sound unit
twin seed 11: 24000 frames, 23180 compared, 0 differ; 1012 frames inside longer work (0 of speech), 21684 line interrupts, 6 overruns, 91 with stack bytes under $190; 172806 writes to the sound unit
twin seed 12: 24000 frames, 23204 compared, 0 differ; 961 frames inside longer work (0 of speech), 22801 line interrupts, 6 overruns, 67 with stack bytes under $190; 175365 writes to the sound unit
twin seed 100: 24000 frames, 22256 compared, 0 differ; 1742 frames inside longer work (1440 of speech), 56843 line interrupts, 0 overruns, 22 with stack bytes under $190; 398190 writes to the sound unit
twin seed 101: 24000 frames, 23092 compared, 0 differ; 923 frames inside longer work (603 of speech), 63211 line interrupts, 0 overruns, 26 with stack bytes under $190; 280633 writes to the sound unit
twin seed 102: 24000 frames, 21834 compared, 0 differ; 2195 frames inside longer work (1801 of speech), 44272 line interrupts, 0 overruns, 105 with stack bytes under $190; 475703 writes to the sound unit
twin seed 103: 24000 frames, 20876 compared, 0 differ; 3119 frames inside longer work (2804 of speech), 50886 line interrupts, 0 overruns, 18 with stack bytes under $190; 599432 writes to the sound unit
twin seed 104: 24000 frames, 23295 compared, 0 differ; 717 frames inside longer work (363 of speech), 35099 line interrupts, 0 overruns, 112 with stack bytes under $190; 203728 writes to the sound unit
twin seed 105: 24000 frames, 23583 compared, 0 differ; 419 frames inside longer work (130 of speech), 28270 line interrupts, 0 overruns, 5 with stack bytes under $190; 153219 writes to the sound unit
twin seed 106: 24000 frames, 23317 compared, 0 differ; 725 frames inside longer work (302 of speech), 47090 line interrupts, 0 overruns, 243 with stack bytes under $190; 211939 writes to the sound unit
twin seed 107: 0 differ, ended early: frame 1217: the ROM stopped at A9E8, state 00, last event 12.283
twin seed 108: 0 differ, ended early: frame 21811: the ROM stopped at A9B1, state 00, last event 3.317
twin seed 109: 24000 frames, 20520 compared, 0 differ; 3476 frames inside longer work (3204 of speech), 70213 line interrupts, 0 overruns, 0 with stack bytes under $190; 743158 writes to the sound unit
twin seed 110: 24000 frames, 22615 compared, 0 differ; 1393 frames inside longer work (1048 of speech), 49646 line interrupts, 0 overruns, 61 with stack bytes under $190; 315315 writes to the sound unit
twin seed 111: 24000 frames, 23049 compared, 0 differ; 947 frames inside longer work (646 of speech), 61589 line interrupts, 0 overruns, 9 with stack bytes under $190; 290090 writes to the sound unit
twin seed 112: 24000 frames, 22866 compared, 0 differ; 1076 frames inside longer work (716 of speech), 51238 line interrupts, 73 overruns, 205 with stack bytes under $190; 277458 writes to the sound unit
twin seed 113: 24000 frames, 18463 compared, 0 differ; 5534 frames inside longer work (5261 of speech), 70989 line interrupts, 0 overruns, 2 with stack bytes under $190; 1045901 writes to the sound unit
twin seed 114: 24000 frames, 21886 compared, 0 differ; 2111 frames inside longer work (1808 of speech), 53495 line interrupts, 0 overruns, 15 with stack bytes under $190; 460221 writes to the sound unit
twin seed 115: 24000 frames, 22765 compared, 0 differ; 1231 frames inside longer work (917 of speech), 47991 line interrupts, 0 overruns, 7 with stack bytes under $190; 280987 writes to the sound unit
twin seed 200: 24000 frames, 23403 compared, 0 differ; 734 frames inside longer work (0 of speech), 48044 line interrupts, 4 overruns, 110 with stack bytes under $190; 125591 writes to the sound unit
twin seed 201: 24000 frames, 23353 compared, 0 differ; 835 frames inside longer work (0 of speech), 58466 line interrupts, 5 overruns, 196 with stack bytes under $190; 152748 writes to the sound unit
twin seed 202: 24000 frames, 23391 compared, 0 differ; 758 frames inside longer work (0 of speech), 46707 line interrupts, 4 overruns, 169 with stack bytes under $190; 129941 writes to the sound unit
twin seed 203: 24000 frames, 23382 compared, 0 differ; 775 frames inside longer work (0 of speech), 52154 line interrupts, 4 overruns, 122 with stack bytes under $190; 140886 writes to the sound unit
twin seed 204: 24000 frames, 23401 compared, 0 differ; 730 frames inside longer work (0 of speech), 44208 line interrupts, 4 overruns, 132 with stack bytes under $190; 124464 writes to the sound unit
twin seed 205: 24000 frames, 23424 compared, 0 differ; 731 frames inside longer work (0 of speech), 64207 line interrupts, 4 overruns, 226 with stack bytes under $190; 149886 writes to the sound unit
twin seed 206: 24000 frames, 23444 compared, 0 differ; 673 frames inside longer work (0 of speech), 34933 line interrupts, 3 overruns, 68 with stack bytes under $190; 105160 writes to the sound unit
twin seed 207: 24000 frames, 23432 compared, 0 differ; 692 frames inside longer work (0 of speech), 44102 line interrupts, 3 overruns, 88 with stack bytes under $190; 125291 writes to the sound unit
twin seed 208: 24000 frames, 23452 compared, 0 differ; 668 frames inside longer work (0 of speech), 46413 line interrupts, 3 overruns, 126 with stack bytes under $190; 122665 writes to the sound unit
twin seed 209: 24000 frames, 23412 compared, 0 differ; 732 frames inside longer work (0 of speech), 63263 line interrupts, 4 overruns, 211 with stack bytes under $190; 151852 writes to the sound unit
twin seed 210: 24000 frames, 23440 compared, 0 differ; 686 frames inside longer work (0 of speech), 53645 line interrupts, 3 overruns, 149 with stack bytes under $190; 129492 writes to the sound unit
twin seed 211: 24000 frames, 23451 compared, 0 differ; 665 frames inside longer work (0 of speech), 42271 line interrupts, 3 overruns, 113 with stack bytes under $190; 116140 writes to the sound unit
twin seed 300: 24000 frames, 23486 compared, 0 differ; 557 frames inside longer work (0 of speech), 29094 line interrupts, 1 overruns, 8 with stack bytes under $190; 161403 writes to the sound unit
twin seed 301: 24000 frames, 23537 compared, 0 differ; 486 frames inside longer work (0 of speech), 29238 line interrupts, 0 overruns, 1 with stack bytes under $190; 160513 writes to the sound unit
twin seed 302: 24000 frames, 23387 compared, 0 differ; 588 frames inside longer work (0 of speech), 34479 line interrupts, 90 overruns, 3 with stack bytes under $190; 168748 writes to the sound unit
twin seed 303: 24000 frames, 23400 compared, 0 differ; 571 frames inside longer work (0 of speech), 33315 line interrupts, 86 overruns, 1 with stack bytes under $190; 193435 writes to the sound unit
twin seed 304: 24000 frames, 23455 compared, 0 differ; 479 frames inside longer work (0 of speech), 25718 line interrupts, 85 overruns, 1 with stack bytes under $190; 191278 writes to the sound unit
twin seed 305: 24000 frames, 23540 compared, 0 differ; 484 frames inside longer work (0 of speech), 29423 line interrupts, 0 overruns, 1 with stack bytes under $190; 194442 writes to the sound unit
twin seed 306: 24000 frames, 23527 compared, 0 differ; 509 frames inside longer work (0 of speech), 29390 line interrupts, 0 overruns, 5 with stack bytes under $190; 156840 writes to the sound unit
twin seed 307: 24000 frames, 23401 compared, 0 differ; 573 frames inside longer work (0 of speech), 33809 line interrupts, 82 overruns, 4 with stack bytes under $190; 190317 writes to the sound unit
```

## Frames of the PC program
```
frame seed 1: 8510 the same, 0 with other memory, 0 with another picture (0 pixels), 0 with another picture unit, 0 with a known difference in the picture, 489 skipped, 0 with the ball's picture out of the stack; 1 late; by state:
frame seed 2: 8662 the same, 0 with other memory, 0 with another picture (0 pixels), 0 with another picture unit, 0 with a known difference in the picture, 337 skipped, 0 with the ball's picture out of the stack; 0 late; by state:
frame seed 3: 8441 the same, 0 with other memory, 0 with another picture (0 pixels), 0 with another picture unit, 0 with a known difference in the picture, 558 skipped, 0 with the ball's picture out of the stack; 1 late; by state:
frame seed 4: 7931 the same, 0 with other memory, 0 with another picture (0 pixels), 0 with another picture unit, 0 with a known difference in the picture, 1068 skipped, 0 with the ball's picture out of the stack; 42 late; by state:
frame seed 5: 8525 the same, 0 with other memory, 0 with another picture (0 pixels), 0 with another picture unit, 2 with a known difference in the picture, 472 skipped, 0 with the ball's picture out of the stack; 0 late; by state:
frame seed 6: 8685 the same, 0 with other memory, 0 with another picture (0 pixels), 0 with another picture unit, 2 with a known difference in the picture, 312 skipped, 0 with the ball's picture out of the stack; 0 late; by state:
frame seed 7: 8409 the same, 0 with other memory, 0 with another picture (0 pixels), 0 with another picture unit, 2 with a known difference in the picture, 588 skipped, 0 with the ball's picture out of the stack; 0 late; by state:
frame seed 8: 8362 the same, 0 with other memory, 0 with another picture (0 pixels), 0 with another picture unit, 2 with a known difference in the picture, 635 skipped, 0 with the ball's picture out of the stack; 0 late; by state:
frame seed 9: 8509 the same, 0 with other memory, 0 with another picture (0 pixels), 0 with another picture unit, 0 with a known difference in the picture, 490 skipped, 0 with the ball's picture out of the stack; 1 late; by state:
frame seed 10: 8622 the same, 0 with other memory, 0 with another picture (0 pixels), 0 with another picture unit, 0 with a known difference in the picture, 377 skipped, 0 with the ball's picture out of the stack; 0 late; by state:
frame seed 11: 8503 the same, 0 with other memory, 0 with another picture (0 pixels), 0 with another picture unit, 0 with a known difference in the picture, 496 skipped, 0 with the ball's picture out of the stack; 0 late; by state:
frame seed 12: 8312 the same, 0 with other memory, 0 with another picture (0 pixels), 0 with another picture unit, 0 with a known difference in the picture, 687 skipped, 0 with the ball's picture out of the stack; 4 late; by state:
frame seed 100: 6217 the same, 0 with other memory, 0 with another picture (0 pixels), 0 with another picture unit, 0 with a known difference in the picture, 670 skipped, 0 with the ball's picture out of the stack; 0 late; by state:
frame seed 101: 8640 the same, 0 with other memory, 0 with another picture (0 pixels), 0 with another picture unit, 0 with a known difference in the picture, 359 skipped, 0 with the ball's picture out of the stack; 0 late; by state:
frame seed 102: 8006 the same, 0 with other memory, 0 with another picture (0 pixels), 0 with another picture unit, 0 with a known difference in the picture, 993 skipped, 0 with the ball's picture out of the stack; 0 late; by state:
frame seed 103: 3684 the same, 0 with other memory, 0 with another picture (0 pixels), 0 with another picture unit, 0 with a known difference in the picture, 610 skipped, 0 with the ball's picture out of the stack; 0 late; by state:
frame seed 104: 1062 the same, 0 with other memory, 0 with another picture (0 pixels), 0 with another picture unit, 0 with a known difference in the picture, 237 skipped, 34 with the ball's picture out of the stack; 0 late; by state:
frame seed 105: 8062 the same, 0 with other memory, 0 with another picture (0 pixels), 0 with another picture unit, 0 with a known difference in the picture, 937 skipped, 0 with the ball's picture out of the stack; 0 late; by state:
frame seed 106: 8701 the same, 0 with other memory, 0 with another picture (0 pixels), 0 with another picture unit, 0 with a known difference in the picture, 296 skipped, 2 with the ball's picture out of the stack; 0 late; by state:
frame seed 107: 4912 the same, 0 with other memory, 0 with another picture (0 pixels), 0 with another picture unit, 0 with a known difference in the picture, 419 skipped, 0 with the ball's picture out of the stack; 0 late; by state:
work from state 00 (46): 12 times, frames on average: ROM 109.9, PC 109.9
work from state 00 (FF): 61 times, frames on average: ROM 3.0, PC 3.0
work from state 08 (02): 36 times, frames on average: ROM 133.1, PC 133.1
work from state 0A (FF): 17 times, frames on average: ROM 14.0, PC 14.0
work from state 0E (0E): 1 times, frames on average: ROM 0.0, PC 0.0
work from state 12 (12): 2 times, frames on average: ROM 33.0, PC 33.0
work from state 14 (14): 12 times, frames on average: ROM 0.0, PC 0.0
work from state 18 (FF): 4 times, frames on average: ROM 13.5, PC 13.5
work from state 1A (FF): 23 times, frames on average: ROM 3.0, PC 3.0
work from state 20 (FF): 52 times, frames on average: ROM 6.1, PC 6.1
work from state 24 (FF): 10 times, frames on average: ROM 6.7, PC 6.1
work from state 2C (FF): 2 times, frames on average: ROM 6.0, PC 6.0
work from state 32 (FF): 12 times, frames on average: ROM 0.0, PC 0.0
work from state 36 (FF): 17 times, frames on average: ROM 11.2, PC 11.2
work from state 3A (FF): 12 times, frames on average: ROM 9.2, PC 9.2
work from state 3C (FF): 18 times, frames on average: ROM 1.0, PC 1.0
work from state 3E (FF): 9 times, frames on average: ROM 14.0, PC 14.0
work from state 42 (FF): 15 times, frames on average: ROM 9.8, PC 9.3
work from state 4A (FF): 9 times, frames on average: ROM 6.0, PC 6.0
work from state 56 (FF): 4 times, frames on average: ROM 6.0, PC 6.0
```

## Single calls
```
routine               calls  compared  changed  failed skipped
UpdateBalls           13322     40317    39255       0       1  PASS
WalkBall               5024     31527    31527       0       0  PASS
HitWallType             579     19675    19675       0      72  PASS
RideRail               4598     35667    34626       0      49  PASS
ResolveHit              579     19727    19727       0      20  PASS
MarkFreeMove           4445     31311    28303       0       0  PASS
FreeStuckBall           579     19747    16737       0       0  PASS
GravityStep            9622     38455    35810       0       0  PASS
VelocityToSpeed         579     19747    16473       0       0  PASS
AngleToVelocity         244     16380    16380       0       0  PASS
NextRandom            12896     40231    40231       0       0  PASS
UpdateFlippers        13322     40520    37316       0       0  PASS
CameraDown            33801     49757    22515       0       0  PASS
CameraUp               4424     31948    30135       0       0  PASS
HitLight                 26      2522     2522       0       0  PASS
HitGearTarget             3       291      291       0       0  PASS
LightNextTarget          18      1675      852       0      71  PASS
ShowMessage               3       291      291       0       0  PASS
AddScore(1)              23      2231     2219       0       0  PASS
AddScore(2)              15      1455     1443       0       0  PASS
AddScore(3)               5       485      481       0       0  PASS
ClearFrameScore       33977     50107    19245       0       0  PASS
BankFrameScore        33956     49537    19241       0       0  PASS
SpinSpinners           6396     36800    34986       0       0  PASS
DrainBall                 9       873      873       0       0  PASS
ReadPads              67179     65084    29499       0       0  PASS
DrawFlippers          13301     40316    40117       0       0  PASS
DrawPlunger            3501     34727    34571       0       0  PASS
DrawObjects           26602     46490    30156       0       0  PASS
DrawBallPicture        6428     35883    34582       0     836  PASS
PickMessageText       34602     49753    47282       0       0  PASS
DrawDisplay           34548     50022    44587       0       0  PASS
SoundTick             77045     68545    68536       0     660  PASS
StartTune               147       147      147       0       0  PASS
ChooseMusic           13333     39674    30788       0       0  PASS
MovePictureParts      13358     40303    22059       0       0  PASS
UpdateObjects          6396     35680    35680       0    1026  PASS
OpenStageDoor            10       970      970       0       0  PASS
SplintersAt               1        97       97       0       0  PASS
LoadTiles               222       222      195       0       0  PASS
PutPicture              451       451        0       0       0  PASS
LoadGlyphs low           15        15        0       0       0  PASS
LoadGlyphs high          12        12       12       0       0  PASS
LoadGlyphs both          12        12       12       0       0  PASS
Fade                   3705      1812     1812       0       0  PASS
SetSplits             13364     39979    19636       0       0  PASS
StopAndClear            149       149      106       0       0  PASS
PutTablePicture          27        27        0       0       0  PASS
WavySplits           836442    105928    23494       0       0  PASS
ClearGameMemory          21        21       13       0       0  PASS
ClearTiles               38        38        0       0       0  PASS
Nmi, screens          33609     77389    77389       0       0  PASS
Nmi, no picture        1637      1371     1332       0       0  PASS
Nmi, stages           28613     39319    39319       0    1169  PASS
PlayNmi               13322     35279    35279       0    4566  PASS
UpdatePlunger          3448     34842    32364       0       0  PASS
PlayFrame             13322     36214    36214       0    4266  PASS
UpdateLamps            6444     36961    35606       0       0  PASS
DrawLamps             13293     40364    31702       0       0  PASS
GrowJackpot           13301     40106     1388       0       0  PASS
1615 frames compared up to the end of a ball, the pause menu or speech
8 seeds; the ROM ran 21129 different instructions in calls that agreed

hybrid seed 1: 14000 frames, 6932 calls answered by the C, 0 wrong, 0 frames differ
hybrid seed 2: 14000 frames, 8824 calls answered by the C, 0 wrong, 0 frames differ
hybrid seed 3: 14000 frames, 6824 calls answered by the C, 0 wrong, 0 frames differ
hybrid seed 4: 14000 frames, 6044 calls answered by the C, 0 wrong, 0 frames differ
hybrid seed 5: 14000 frames, 558 calls answered by the C, 0 wrong, 0 frames differ
hybrid seed 6: 14000 frames, 1856 calls answered by the C, 0 wrong, 0 frames differ
hybrid seed 7: 14000 frames, 1948 calls answered by the C, 0 wrong, 0 frames differ
hybrid seed 8: 14000 frames, 712 calls answered by the C, 0 wrong, 0 frames differ
```

Skipped, the first of each seed and routine:
```
      3   skipped DrawBallPicture (altered): the ROM did not come back
      3   skipped HitWallType (altered): the ROM did not come back
      3   skipped LightNextTarget (altered): the ROM did not come back
      3   skipped PlayFrame (altered): the ROM draws its own stack
      3   skipped PlayNmi (altered): the ROM draws its own stack
      1   skipped ResolveHit (altered): the ROM did not come back
      3   skipped RideRail (altered): the ROM did not come back
      3   skipped SoundTick (altered): a sound or picture list leads nowhere
      3   skipped UpdateObjects (altered): the ROM did not come back
```
