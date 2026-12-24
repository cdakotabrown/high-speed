; ---- rules --------------------------------------------------------------------------------------------------------------------

; A = 0-99, Y = which pair of digits (0 = the highest). No division is needed to show such a score, only one per pair.
; Keeps X.
add_score:
@pair:
  clc
  adc score,y
  cmp #100
  bcc @fits
  sbc #100                      ; (carry is set)
  sta score,y
  lda #1
  dey
  bpl @pair
  rts
@fits:
  sta score,y
  rts

want_sound:                     ; A = sound; the more important one wins
  cmp sound
  bcc :+
  sta sound
: rts

serve:                          ; a ball that is not in play goes to the plunger. Keeps X.
  txa
  pha
  ldx #BALLS-1
: lda kind,x
  beq @this
  dex
  bpl :-
  bmi @done
@this:
  lda #0
  sta vxl,x
  sta vxh,x
  sta over,x
  sta still,x
  jsr on_path
  lda path0_x
  sta xp,x
  lda path0_y
  sta yp,x
@done:
  pla
  tax
  rts

rules:
  lda playing
  bne @play
  lda pad_new
  and #P_START
  beq @out
  lda #0
  sta score
  sta score+1
  sta score+2
  sta score+3
  lda #1
  sta playing
  lda #3
  sta balls_left
  jmp serve
@out:
  rts
@play:
  lda pad_new
  and #P_SELECT                 ; a second ball, to try things
  beq :+
  jsr serve
: ldx #BALLS-1
@ball:
  lda kind,x
  cmp #FREE
  bne @next
  lda yp,x
  cmp #236
  bcc @on_table
  lda #NONE                     ; lost
  sta kind,x
  lda kind
  ora kind+1
  bne @next                     ; there is another one
  lda #S_LOST
  jsr want_sound
  dec balls_left
  beq @over
  jsr serve
  jmp @next
@over:
  lda #0
  sta playing
  beq @next
@on_table:
  lda xp,x                      ; a ball that lies still for a second is thrown out. There is always a place you did not think of.
  cmp lastx,x
  bne @moves
  lda yp,x
  cmp lasty,x
  bne @moves
  cmp #190                      ; on the flippers it may lie
  bcs @moves
  inc still,x
  lda still,x
  cmp #STUCK
  bcc @next
  lda #0
  sta still,x
  sta vxl,x
  lda #<-$0180
  sta vyl,x
  lda #>-$0180
  sta vyh,x
  jsr random
  lsr a
  lda #1
  bcs :+
  lda #$FF
: sta vxh,x
  bne @next
@moves:
  lda #0
  sta still,x
  lda xp,x
  sta lastx,x
  lda yp,x
  sta lasty,x
@next:
  dex
  bpl @ball
  rts
