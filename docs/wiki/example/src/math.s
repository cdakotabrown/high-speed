; ---- numbers: none of these touch X, the number of the ball ----------------------------------------------------------------

; A = a random byte. 16-bit shift register; must not start with 0.
random:
  lda rng+1
  lsr a
  sta rng+1
  lda rng
  ror a
  sta rng
  bcc :+
  lda rng+1
  eor #$B4
  sta rng+1
: lda rng
  rts

; mula * mulb -> A (high byte), mula (low byte). About 150 cycles.
multiply:
  lda #0
  ldy #8
  lsr mula
@bit:
  bcc :+
  clc
  adc mulb
: ror a
  ror mula
  dey
  bne @bit
  rts

; axl/axh = |vx|, ayl/ayh = |vy|
absolute:
  lda vxl,x
  sta axl
  lda vxh,x
  sta axh
  bpl :+
  sec
  lda #0
  sbc axl
  sta axl
  lda #0
  sbc axh
  sta axh
: lda vyl,x
  sta ayl
  lda vyh,x
  sta ayh
  bpl :+
  sec
  lda #0
  sbc ayl
  sta ayl
  lda #0
  sbc ayh
  sta ayh
: rts

; velocity -> speed, angle
to_polar:
  jsr absolute
  lda axh                       ; |vx| in 1/32 pixel: 8 bits, if it is under 8 pixels per frame
  sta t0
  lda axl
  .repeat 3
  lsr t0
  ror a
  .endrepeat
  sta t1
  lda ayh
  sta t0
  lda ayl
  .repeat 3
  lsr t0
  ror a
  .endrepeat
  tay
  sty t2
  ldy t1                        ; sum of the squares, out of a table
  lda sq_lo,y
  ldy t2
  clc
  adc sq_lo,y
  sta sum
  ldy t1
  lda sq_hi,y
  ldy t2
  adc sq_hi,y
  sta sum+1
  lda #0                        ; the root, bit by bit from the top: is (speed | bit) squared still not too much?
  sta speed
  lda #$80
  sta t0
@root:
  lda speed
  ora t0
  tay
  lda sum
  cmp sq_lo,y
  lda sum+1
  sbc sq_hi,y
  bcc :+
  sty speed
: lsr t0
  bne @root
  ldy #11                       ; double both until the larger fills four bits of the high byte ...
@shift:
  lda axh
  ora ayh
  and #$08
  bne @full
  asl axl
  rol axh
  asl ayl
  rol ayh
  dey
  bne @shift
@full:
  lda ayh                       ; ... then a table of 16 x 16 knows the angle within the quarter
  and #$0F
  sta t0
  lda axh
  asl a
  asl a
  asl a
  asl a
  ora t0
  tay
  lda arctan,y
  sta angle                     ; right for up and to the right
  lda vyh,x
  bmi @up
  lda vxh,x
  bmi @down_left
  lda #128                      ; down, right: 128 - q
  sec
  sbc angle
  sta angle
  rts
@down_left:
  lda angle                     ; 128 + q
  clc
  adc #128
  sta angle
  rts
@up:
  lda vxh,x
  bpl :+
  lda #0                        ; up, left: -q
  sec
  sbc angle
  sta angle
: rts

; speed, angle -> velocity
from_polar:
  ldy angle
  lda sine,y
  jsr times_speed
  ldy angle
  bpl :+
  jsr negate
: lda mula
  sta vxl,x
  lda t0
  sta vxh,x
  lda angle
  clc
  adc #64
  tay
  lda sine,y
  jsr times_speed
  lda angle
  clc
  adc #64
  bmi :+                        ; 64 .. 191 is down
  jsr negate
: lda mula
  sta vyl,x
  lda t0
  sta vyh,x
  rts
times_speed:                    ; t0:mula = speed * A / 16
  sta mulb
  lda speed
  sta mula
  jsr multiply
  .repeat 4
  lsr a
  ror mula
  .endrepeat
  sta t0
  rts
negate:                         ; t0:mula
  sec
  lda #0
  sbc mula
  sta mula
  lda #0
  sbc t0
  sta t0
  rts
