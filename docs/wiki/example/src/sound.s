; ---- sound: one voice. An effect is a list of steps: duty and volume, period (low, high), frames; 0 ends it --------------------------------
play_sound:
  lda sound
  beq @go_on
  cmp fx_now                    ; the more important one stays
  bcc @go_on
  sta fx_now
  tay
  lda fx_lo-1,y
  sta fx_ptr
  lda fx_hi-1,y
  sta fx_ptr+1
  lda #1
  sta fx_left
@go_on:
  lda fx_now
  beq @out
  dec fx_left
  bne @out
  ldy #0
  lda (fx_ptr),y
  beq @end
  sta $4000
  lda #$08                      ; no sweep
  sta $4001
  iny
  lda (fx_ptr),y
  sta $4002
  iny
  lda (fx_ptr),y
  sta $4003
  iny
  lda (fx_ptr),y
  sta fx_left
  lda fx_ptr
  clc
  adc #4
  sta fx_ptr
  bcc @out
  inc fx_ptr+1
@out:
  rts
@end:
  sta fx_now
  lda #$30
  sta $4000
  rts
fx_lo: .byte <fx_wall, <fx_sling, <fx_bumper, <fx_flip, <fx_ramp, <fx_lost
fx_hi: .byte >fx_wall, >fx_sling, >fx_bumper, >fx_flip, >fx_ramp, >fx_lost
fx_wall:   .byte $33,$F0,$02,1, $31,$F0,$03,1, 0
fx_sling:  .byte $B8,$80,$01,1, $B6,$40,$01,2, $B3,$00,$01,2, 0
fx_bumper: .byte $BC,$C0,$00,2, $BA,$90,$00,2, $B7,$C0,$00,2, $B4,$90,$00,2, 0
fx_flip:   .byte $36,$00,$05,1, $33,$00,$06,2, 0
fx_ramp:   .byte $B8,$D5,$00,4, $B8,$A9,$00,4, $B8,$8E,$00,4, $BA,$6A,$00,10, $B5,$6A,$00,6, 0
fx_lost:   .byte $BA,$AB,$01,8, $BA,$FC,$01,8, $BA,$57,$02,8, $B9,$AB,$02,20, $B5,$AB,$02,10, 0
