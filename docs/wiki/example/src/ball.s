; ---- a ball in flight. X = ball ---------------------------------------------------------------------------------------------

; Is the pixel tx, ty wall? Z clear if so. Leaves the number of the tile in `tile`.
solid:
  lda ty
  lsr a
  lsr a
  lsr a
  tay
  lda col_row_lo,y
  sta ptr
  lda col_row_hi,y
  sta ptr+1
  lda tx
  lsr a
  lsr a
  lsr a
  tay
  lda (ptr),y
  sta tile
  ldy #0                        ; col_bits + tile * 8
  sty ptr2+1
  .repeat 3
  asl a
  rol ptr2+1
  .endrepeat
  clc
  adc #<col_bits
  sta ptr2
  lda ptr2+1
  adc #>col_bits
  sta ptr2+1
  lda ty
  and #7
  tay
  lda (ptr2),y
  sta t0
  lda tx
  and #7
  tay
  lda t0
  and pixel_bit,y
  rts
pixel_bit: .byte $80, $40, $20, $10, $08, $04, $02, $01

; One step of at most a pixel on one axis: first the whole pixels, last the fraction. moved = 1 if it came to the next pixel.
.macro STEP whole, frac, sub, pos, sign, moved
  .local fraction, back, minus, no, yes, done
  lda whole
  beq fraction
  dec whole
  lda sign,x
  bmi back
  inc pos,x
  bne yes                       ; (at 255 it would go on in the next line, which does no harm either)
back:
  dec pos,x
  jmp yes
fraction:
  lda sign,x
  bmi minus
  clc
  lda sub,x
  adc frac
  sta sub,x
  lda #0
  sta frac
  bcc no
  inc pos,x
  jmp yes
minus:
  sec
  lda sub,x
  sbc frac
  sta sub,x
  lda #0
  sta frac
  bcs no
  dec pos,x
yes:
  lda #1
  bne done
no:
  lda #0
done:
  sta moved
.endmacro

fly:
  clc                           ; gravity
  lda vyl,x
  adc #GRAVITY
  sta vyl,x
  lda vyh,x
  adc #0
  sta vyh,x
  bmi @fine
  cmp #>MAX_FALL
  bcc @fine
  bne @clamp
  lda vyl,x
  cmp #<MAX_FALL+1
  bcc @fine
@clamp:
  lda #<MAX_FALL
  sta vyl,x
  lda #>MAX_FALL
  sta vyh,x
@fine:
  jsr absolute
fly_walk:                          ; pixel by pixel: no speed carries the ball through a wall
  lda xs,x
  sta frxs
  lda xp,x
  sta frx
  lda ys,x
  sta frys
  lda yp,x
  sta fry
  STEP axh, axl, xs, xp, vxh, movedx
  STEP ayh, ayl, ys, yp, vyh, movedy
  lda movedx
  ora movedy
  bne :+
  rts                           ; the whole way was free
: lda xp,x
  sta tx
  lda yp,x
  sta ty
  jsr solid
  bne :+
  jmp fly_walk
:
  lda ty                        ; a wall: which quarter of the tile? It knows the wall's direction and material.
  and #4
  lsr a
  sta t0
  lda tx
  and #4
  lsr a
  lsr a
  ora t0
  sta t0
  lda #0
  sta ptr2+1
  lda tile
  asl a
  rol ptr2+1
  asl a
  rol ptr2+1
  ora t0
  clc
  adc #<col_wall
  sta ptr2
  lda ptr2+1
  adc #>col_wall
  sta ptr2+1
  ldy #0
  lda (ptr2),y
  sta wall

  ; Back to the last free pixel, but only on the axis that is blocked. With both a ball could never roll down a slope.
  lda movedx
  beq @y_back                   ; only y came to a new pixel
  lda movedy
  beq @x_back
  lda fry                       ; both: is the new x free by itself?
  sta ty
  jsr solid
  beq @y_back
  lda frx                       ; the new y?
  sta tx
  lda yp,x
  sta ty
  jsr solid
  beq @x_back
  jsr @put_x
@y_back:
  lda frys
  sta ys,x
  lda fry
  sta yp,x
  jmp bounce
@x_back:
  jsr @put_x
  jmp bounce
@put_x:
  lda frxs
  sta xs,x
  lda frx
  sta xp,x
  rts

; ---- the bounce: `wall` = direction the wall looks in (6 bits, in steps of 4), material (2 bits) --------------------------------------
bounce:
  jsr to_polar
  lda wall
  and #$FC
  sta nrm
  lda wall
  and #3
  cmp #3                        ; the mouth of the ramp takes a ball that comes from below and is fast enough
  bne @wall
  lda vyh,x
  bpl @wall
  lda speed
  cmp #40
  bcc @wall
  jmp enter_ramp
@wall:
  lda nrm                       ; new angle = 2 * normal + 128 - old. Counted from the normal: normal + 128 - old
  clc
  adc #128
  sec
  sbc angle
  sta t1
  clc
  adc #64
  bpl :+
  jmp @leaving                  ; it is on its way out already: no second bounce
:
  lda t1
  bpl :+
  eor #$FF
  clc
  adc #1
: sta t2                        ; 0 = straight off the wall .. 64 = along it
  lda wall
  and #3
  cmp #1
  beq @turn                     ; bumpers take nothing
  lda t2
  cmp #44
  bcs @flatten                  ; it only grazes
  cmp #24
  lda speed
  bcs :+                        ; branch before the shifts: they change the carry
  lsr a                         ; hard hits lose 1/4
  lsr a
  jmp @lose
: lsr a                         ; the others 1/8
  lsr a
  lsr a
@lose:
  sta t0
  lda speed
  sec
  sbc t0
  sta speed
@flatten:                       ; and the way out is flatter than the way in, or a ball would never stop hopping
  lda #64
  sec
  sbc t2
  lsr a
  lsr a
  clc
  adc t2
  sta t2
@turn:
  lda t1
  bmi :+
  lda nrm
  clc
  adc t2
  jmp @turned
: lda nrm
  sec
  sbc t2
@turned:
  sta angle

  lda wall
  and #3
  beq @plain
  cmp #1
  beq @bumper
  cmp #2
  bne @plain
  lda speed                     ; slingshot: only if it is hit with some force
  cmp #24
  bcc @plain
  clc
  adc #48
  sta speed
  jsr random
  and #7
  clc
  adc nrm
  sec
  sbc #4
  sta angle
  lda #10
  ldy #3
  jsr add_score
  lda #S_SLING
  jsr want_sound
  jmp @limit
@bumper:
  lda speed
  clc
  adc #40
  sta speed
  jsr random                    ; never the same way twice
  and #15
  clc
  adc angle
  sec
  sbc #8
  sta angle
  lda #1
  ldy #2
  jsr add_score
  lda #S_BUMPER
  jsr want_sound
  jmp @limit
@plain:
  lda speed
  cmp #32
  bcc @limit
  lda #S_WALL
  jsr want_sound
@limit:
  lda speed
  cmp #SPEED_MAX+1
  bcc :+
  lda #SPEED_MAX
  sta speed
: jsr from_polar
@leaving:
  lda wall                      ; a slope pushes the ball down along itself. Small speeds would get lost in the rounding otherwise.
  lsr a
  lsr a
  tay
  lda roll_push,y
  ; fall through: A, signed, is added to vx

add_vx:
  sta t0
  ldy #0
  cmp #0
  bpl :+
  dey
: sty t1
  clc
  adc vxl,x
  sta vxl,x
  lda t1
  adc vxh,x
  sta vxh,x
  rts
