; ---- flippers -----------------------------------------------------------------------------------------------------------------
; A flipper is a line: for each of three positions and each column the height at which a ball lies on it. If the line passes the
; ball while the flipper goes up, the ball is thrown, and how depends on nothing but the column. Otherwise the ball rolls on it.
flip_base: .byte 0, FLIP_COLS, 2*FLIP_COLS
flip_roll: .byte 20, 0, 256-20  ; down: towards the tip; up: towards the pivot
flip_pad:  .byte P_LEFT, P_A|P_B

flippers:
  ldx #1
@move:
  lda #0
  sta rises,x
  lda playing
  beq @down
  lda pad
  and flip_pad,x
  beq @down
  lda flip,x
  cmp #2
  bcs @next
  cmp #0
  bne :+
  lda #S_FLIP
  jsr want_sound
: inc flip,x
  inc rises,x
  bne @next
@down:
  lda flip,x
  beq @next
  dec flip,x
@next:
  dex
  bpl @move

  ldx #BALLS-1
@ball:
  lda kind,x
  cmp #FREE
  bne @done
  jsr @one
@done:
  dex
  bpl @ball
  rts

@one:
  ldy #0                        ; which one, and how far from its pivot?
  lda xp,x
  cmp #112
  bcs @right
  sec
  sbc #FLIP_LEFT_X
  jmp :+
@right:
  iny
  lda #FLIP_RIGHT_X
  sec
  sbc xp,x
: sty t0                        ; t0 = flipper
  cmp #FLIP_COLS
  bcs @beside
  sta t1                        ; t1 = column
  lda flip,y
  tay
  lda flip_base,y
  clc
  adc t1
  tay
  lda flip_height,y
  beq @beside
  sta t2                        ; t2 = the line
  lda yp,x
  cmp t2
  bcs @reached
@above:
  lda #1
  sta over,x
@out:
  rts
@beside:                        ; there is no flipper here
  lda yp,x
  cmp #190
  bcc @above
  cmp #214
  bcc @out
  lda #0
  sta over,x
  rts
@reached:
  lda over,x
  beq @out                      ; it came from below: a flipper is no wall from there
  lda t2
  sta yp,x
  lda #0
  sta ys,x
  ldy t0
  lda rises,y
  beq @lies

  ldy t1                        ; thrown
  lda throw_yl,y
  sta vyl,x
  lda throw_yh,y
  sta vyh,x
  lda throw_xl,y
  sta mula
  lda throw_xh,y
  ldy t0
  sty t1
  sta t0
  lda t1
  beq :+
  jsr negate                    ; the right one is a mirror
: lda mula
  sta vxl,x
  lda t0
  sta vxh,x
  rts

@lies:
  lda vyh,x                     ; falls on it with a pixel per frame or more: a hop with a quarter of that
  bmi @rest
  beq @rest
  lsr a
  sta mulb
  lda vyl,x
  ror a
  lsr mulb
  ror a
  sta mula
  sec
  lda #0
  sbc mula
  sta vyl,x
  lda #0
  sbc mulb
  sta vyh,x
  jmp @roll
@rest:
  lda #0
  sta vyl,x
  sta vyh,x
@roll:
  ldy t0
  lda flip,y
  tay
  lda flip_roll,y
  ldy t0
  beq :+
  eor #$FF
  clc
  adc #1
: jmp add_vx
