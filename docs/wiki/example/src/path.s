; ---- a ball on a path: a bead on a string. X = ball ---------------------------------------------------------------------------
; Ramps, wires, the plunger lane: nothing is simulated there. A path is a list of points one pixel apart, a constant slope, and a
; place where it stops going up. Walls do not matter to a ball on a path.

enter_ramp:
  lda speed                     ; 1/32 -> 1/256 pixel
  sta vxl,x
  lda #0
  .repeat 3
  asl vxl,x
  rol a
  .endrepeat
  sta vxh,x
  lda #1
  jsr on_path
  lda #10                       ; 1000 points
  ldy #2
  jsr add_score
  lda #S_RAMP
  jmp want_sound
on_path:                        ; A = path
  sta path,x
  lda #0
  sta ps,x
  sta pp,x
  lda #RAIL
  sta kind,x
  rts

ride:
  ldy path,x
  lda pp,x                      ; still at the plunger?
  ora vxl,x
  ora vxh,x
  ora path,x
  beq @go                       ; then nothing pulls
  lda pp,x
  cmp path_peak,y
  lda path_slope,y
  bcs :+                        ; behind the highest point it pulls forward
  eor #$FF
  adc #1                        ; (carry is clear)
: jsr add_vx
@go:
  clc
  lda ps,x
  adc vxl,x
  sta ps,x
  lda pp,x
  adc vxh,x
  sta pp,x
  bcs @on
  lda vxh,x
  bpl @on
  jmp @back                     ; below zero: rolled back to the beginning
@on:
  jsr @place
  ldy path,x
  lda pp,x
  cmp path_len,y
  bcs @leave
  rts

@leave:                         ; the end: back on the table, in the path's direction
  lda path_len,y
  sta pp,x
  jsr @place
  ldy path,x
  lda path_exit,y
  sta angle
  lda vxh,x
  sta t0
  lda vxl,x
  .repeat 3
  lsr t0
  ror a
  .endrepeat
  cmp #SPEED_MAX+1
  bcc @fly
  lda #SPEED_MAX
@fly:
  sta speed
  lda #FREE
  sta kind,x
  lda #0
  sta xs,x
  sta ys,x
  jmp from_polar

@back:
  lda #0
  sta pp,x
  sta ps,x
  lda path,x
  beq @plunger
  jsr @place                    ; fell back out of the ramp
  lda #120
  sta angle
  lda #24
  bne @fly
@plunger:
  sta vxl,x
  sta vxh,x
@place:
  ldy path,x
  lda path_xlo,y
  sta ptr
  lda path_xhi,y
  sta ptr+1
  lda path_ylo,y
  sta ptr2
  lda path_yhi,y
  sta ptr2+1
  ldy pp,x
  lda (ptr),y
  sta xp,x
  lda (ptr2),y
  sta yp,x
  rts

; Held: pulled one step per frame. Let go: every ball that waits at the beginning of path 0 gets its speed.
plunger:
  lda pad
  and #P_DOWN
  beq @let_go
  lda pull
  cmp #31
  bcs :+
  inc pull
: rts
@let_go:
  lda pull
  beq @none
  sta mula
  lda #40
  sta mulb
  jsr multiply
  sta t0                        ; t0:mula = pull * 40
  ldx #BALLS-1
@ball:
  lda kind,x
  cmp #RAIL
  bne @next
  lda path,x
  ora pp,x
  ora vxl,x
  ora vxh,x
  bne @next
  lda mula
  sta vxl,x
  lda t0
  sta vxh,x
  lda #S_FLIP
  jsr want_sound
@next:
  dex
  bpl @ball
  lda #0
  sta pull
@none:
  rts
