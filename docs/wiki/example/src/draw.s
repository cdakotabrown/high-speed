; ---- picture ------------------------------------------------------------------------------------------------------------------
load_picture:                   ; picture off, before the first NMI
  lda #$3F
  sta $2006
  lda #$00
  sta $2006
  tax
: lda colours,x
  sta $2007
  inx
  cpx #32
  bne :-
  lda #$20
  sta $2006
  lda #$00
  sta $2006
  lda #<name_table
  sta ptr
  lda #>name_table
  sta ptr+1
  ldx #4                        ; 1024 bytes: 30 rows and the attributes
  ldy #0
: lda (ptr),y
  sta $2007
  iny
  bne :-
  inc ptr+1
  dex
  bne :-
  rts
colours:
  .byte $0F,$11,$01,$31, $0F,$28,$16,$30, $0F,$2A,$1A,$3A, $0F,$30,$10,$30     ; walls, bumpers, slingshots and ramp, text
  .byte $0F,$10,$00,$30, $0F,$27,$17,$38, $0F,$30,$30,$30, $0F,$30,$30,$30     ; ball, flippers

; Everything the next blank needs is made here, in memory.
draw:
  lda #0
  sta oam_at
  ldx #BALLS-1                  ; balls first: what comes first in the list is in front, and stays if a line has more than 8 sprites
@ball:
  lda kind,x
  beq @no_ball
  ldy oam_at
  lda yp,x
  sec
  sbc #4                        ; the middle of the sprite, and sprites appear a line late
  sta oam,y
  lda kind,x
  cmp #RAIL
  bne :+
  lda path,x
  ora pp,x
  bne :+
  lda pull                      ; the plunger is drawn back: so is the ball
  lsr a
  lsr a
  clc
  adc oam,y
  sta oam,y
: lda #1
  sta oam+1,y
  lda #0
  sta oam+2,y
  lda xp,x
  sec
  sbc #3
  sta oam+3,y
  jsr @advance
@no_ball:
  dex
  bpl @ball

  lda frame                     ; the flippers take turns in being first
  and #1
  tax
  jsr @flipper
  txa
  eor #1
  tax
  jsr @flipper

  ldy oam_at                    ; the rest below the picture
  lda #$F8
: sta oam,y
  iny
  iny
  iny
  iny
  bne :-

  ldx #0                        ; score: two digits from each byte
  ldy #0
@pair:
  lda score,x
  stx t1
  ldx #0
: cmp #10
  bcc :+
  sbc #10
  inx
  bne :-
: sta t0
  lda digit_tiles,x
  sta hud,y
  ldx t0
  lda digit_tiles,x
  sta hud+1,y
  iny
  iny
  ldx t1
  inx
  cpx #4
  bne @pair
  ldx balls_left
  lda digit_tiles,x
  sta hud+8
  rts

@advance:
  lda oam_at
  clc
  adc #4
  sta oam_at
  rts

@flipper:                       ; X = 0 left, 1 right (the same tiles, mirrored)
  ldy flip,x
  lda shape_lo,y
  sta ptr
  lda shape_hi,y
  sta ptr+1
  ldy #0
@part:
  lda (ptr),y                   ; dx, dy, tile; 128 ends the list
  cmp #128
  beq @end
  cpx #0
  bne @mirror
  clc
  adc #FLIP_LEFT_X
  jmp :+
@mirror:
  eor #$FF                      ; pivot - dx - 7
  sec
  adc #FLIP_RIGHT_X-7
: sta t0
  iny
  lda (ptr),y
  clc
  adc #FLIP_Y-1
  sta t1
  iny
  lda (ptr),y
  sta t2
  iny
  sty mula
  ldy oam_at
  lda t1
  sta oam,y
  lda t2
  sta oam+1,y
  lda flip_attr,x
  sta oam+2,y
  lda t0
  sta oam+3,y
  jsr @advance
  ldy mula
  bne @part
@end:
  rts
flip_attr: .byte $01, $41
shape_lo: .byte <flip_shape0, <flip_shape1, <flip_shape2
shape_hi: .byte >flip_shape0, >flip_shape1, >flip_shape2
