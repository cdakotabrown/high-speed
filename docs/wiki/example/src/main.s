; A small pinball table for the NES. NROM: 16 KiB of program, 8 KiB of tiles.
; ld65 needs nothing but this file: the parts are included, so that there is one place where the zero page is laid out.
.include "state.inc"

.segment "HEADER"
  .byte "NES", $1A, 1, 1, 1, 0

.segment "ZEROPAGE"
state:                          ; ---- compared with the model from here ...
frame:      .res 1
pad:        .res 1
pad_new:    .res 1              ; buttons that went down in this frame
rng:        .res 2
playing:    .res 1
balls_left: .res 1
pull:       .res 1              ; plunger, 0-31
flip:       .res 2              ; left, right: 0 down, 1, 2 up
score:      .res 4              ; two decimal digits each, highest first
sound:      .res 1              ; what this frame wants to be heard
kind:       .res BALLS
xs:         .res BALLS          ; 1/256 pixel
xp:         .res BALLS          ; pixel
ys:         .res BALLS
yp:         .res BALLS
vxl:        .res BALLS          ; velocity, signed, 1/256 pixel per frame
vxh:        .res BALLS
vyl:        .res BALLS
vyh:        .res BALLS
path:       .res BALLS
ps:         .res BALLS          ; place on the path, with a fraction; its speed is vx
pp:         .res BALLS
over:       .res BALLS          ; the ball is above the flipper's line
still:      .res BALLS
lastx:      .res BALLS
lasty:      .res BALLS
state_end:                      ; ---- ... to here
ready:      .res 1              ; 1: a frame is done and waits for the blank
ptr:        .res 2
ptr2:       .res 2
t0:         .res 1              ; scratch: nobody keeps anything in here over a call
t1:         .res 1
t2:         .res 1
axl:        .res 1              ; |vx| and |vy|
axh:        .res 1
ayl:        .res 1
ayh:        .res 1
sum:        .res 2
speed:      .res 1              ; the ball's other description: 1/32 pixel per frame ...
angle:      .res 1              ; ... and 256 steps, 0 up, 64 right
mula:       .res 1
mulb:       .res 1
tx:         .res 1              ; the pixel that `solid` looks at
ty:         .res 1
tile:       .res 1
movedx:     .res 1
movedy:     .res 1
frxs:       .res 1              ; the last free place
frx:        .res 1
frys:       .res 1
fry:        .res 1
wall:       .res 1
nrm:        .res 1
rises:      .res 2
oam_at:     .res 1
fx_now:     .res 1              ; sound player
fx_ptr:     .res 2
fx_left:    .res 1

.segment "OAM"
oam:        .res 256
.segment "BSS"
hud:        .res 9              ; what the next blank writes: 8 digits, balls

.segment "CODE"
reset:
  sei
  cld
  ldx #$40
  stx $4017
  ldx #$FF
  txs
  inx
  stx $2000
  stx $2001
  stx $4010
  stx $4015
  bit $2002
: bit $2002
  bpl :-
  txa
: sta $00,x
  sta $0100,x
  sta $0300,x
  sta $0400,x
  sta $0500,x
  sta $0600,x
  sta $0700,x
  inx
  bne :-
  lda #$F8                      ; sprites below the picture
: sta oam,x
  inx
  bne :-
: bit $2002
  bpl :-
  lda #$51                      ; any number but 0
  sta rng
  lda #$7E
  sta rng+1
  jsr load_picture
  lda #$01
  sta $4015
  lda #$88                      ; NMI on, sprites from $1000
  sta $2000
  lda #$1E
  sta $2001

; The game runs in the main loop; the NMI only hands over what is ready. If a frame takes too long, the picture stands still for
; a frame and nothing breaks.
loop:
: lda ready
  bne :-
  jsr game_frame
  jsr play_sound
  jsr draw
  lda #1
  sta ready
frame_done:                     ; the test looks at the state here
  jmp loop

nmi:
  pha
  txa
  pha
  tya
  pha
  lda ready
  beq @late
  lda #0
  sta $2003
  lda #>oam
  sta $4014
  bit $2002
  lda #$20                      ; row 1, column 8
  sta $2006
  lda #$28
  sta $2006
  ldx #0
: lda hud,x
  sta $2007
  inx
  cpx #8
  bne :-
  lda #$20
  sta $2006
  lda #$3A
  sta $2006
  lda hud+8
  sta $2007
  lda #0
  sta $2005
  sta $2005
  lda #$88
  sta $2000
  lda #0
  sta ready
@late:
  pla
  tay
  pla
  tax
  pla
irq:
  rti

; One frame of the game. The order matters: balls move first, then the flippers look whether their line has passed a ball.
game_frame:
  inc frame
  jsr random
  lda #0
  sta sound
  jsr read_pad
  jsr plunger
  ldx #BALLS-1
@ball:
  lda kind,x
  beq @next
  cmp #FREE
  bne @rail
  jsr fly
  jmp @next
@rail:
  jsr ride
@next:
  dex
  bpl @ball
  jsr flippers
  jmp rules

read_pad:
  ldy pad                       ; before
  lda #1
  sta $4016
  sta pad                       ; the 1 falls out after eight reads
  lsr a
  sta $4016
: lda $4016
  lsr a
  rol pad
  bcc :-
  tya
  eor #$FF
  and pad
  sta pad_new
  rts

.include "math.s"
.include "ball.s"
.include "path.s"
.include "flipper.s"
.include "rules.s"
.include "draw.s"
.include "sound.s"

.segment "RODATA"
.include "../build/tables.inc"
.segment "VECTORS"
  .word nmi, reset, irq
.segment "CHR"
  .incbin "../build/chr.bin"
