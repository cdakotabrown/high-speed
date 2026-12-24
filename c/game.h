/* High Speed (NES) as readable C. The game's whole state lives in ram[], at the original's addresses; the C keeps none
 * of its own. ROM tables are read from the player's ROM through rom8(). Names: cfg/ram.d, made into build/gen/ram.h. */
#ifndef GAME_H
#define GAME_H
#include <stdint.h>
#include <stdbool.h>
typedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16; typedef int16_t s16; typedef uint32_t u32;
extern u8 ram[0x800];
extern const u8 *prg;                                   /* 128 KiB, 16 banks of 8 KiB */
#include "ram.h"

/* where the banks sit: 0,2,4..C at $A000, 1,3,5..D at $C000, 14 always at $8000, 15 always at $E000 */
static inline u8 rom8(int bank, int addr) { return prg[bank << 13 | (addr & 0x1FFF)]; }
/* a pointer read from a table: the even bank of the pair that is switched in decides what $A000-$DFFF means */
static inline u8 romp(int pair, int addr) { return rom8(addr >= 0xE000 ? 15 : addr >= 0xC000 ? pair + 1 : addr >= 0xA000 ? pair : 14, addr); }

/* what a pointer kept in memory points to: a table in the ROM, or a text that was put together in memory */
static inline u8 mem(int pair, u16 addr) { return addr < 0x2000 ? ram[addr & 0x7FF] : romp(pair, addr); }
static inline u16 rom16(int pair, int addr) { return (u16)(romp(pair, addr) | romp(pair, addr + 1) << 8); }

/* two byte arrays that hold one 16-bit number per ball */
static inline u16 get16(const u8 *lo, const u8 *hi, int i) { return (u16)(lo[i] | hi[i] << 8); }
static inline void set16(u8 *lo, u8 *hi, int i, u16 v) { lo[i] = (u8)v; hi[i] = (u8)(v >> 8); }

/* the console's hardware, by register: the PC program and the tests each bring their own */
void hw_write(u16 reg, u8 v);
u8 hw_read(u16 reg);
void hw_irq_on(void);                                   /* from here on: a waiting line interrupt comes at once */
void hw_spend(int cycles);                              /* time that the original needs here besides the accesses themselves. It counts where
                                                         * registers change in mid-picture, in speech, and roughly in loading */
void hw_waiting(void);                                  /* at the head of a loop that ends when an interrupt has changed something */
void hw_idle(void);                                     /* cli, then a jump to itself: the original stands still until a line interrupt has come and gone */
/* The original jumps to a routine instead of calling it, as its own last step: 3 cycles less than the call that is in the routine's time. */
#define Jumped(call) (hw_spend(-3), call)
#define Fell(call) (hw_spend(-6), call)                 /* or runs on into it: no call at all */
static inline void hw_wait_blank(void) { while (!(hw_read(0x2002) & 0x80)) hw_spend(3); hw_spend(2); }   /* lda $2002; bpl: 7 cycles a turn */
enum { PPUCTRL = 0x2000, PPUMASK, PPUSTATUS, OAMADDR, OAMDATA, PPUSCROLL, PPUADDR, PPUDATA, OAMDMA = 0x4014, SND_CHN, JOY1, JOY2,
  MMC3_SELECT = 0x8000, MMC3_DATA, MMC3_MIRROR = 0xA000, MMC3_IRQLATCH = 0xC000, MMC3_IRQRELOAD, MMC3_IRQOFF = 0xE000, MMC3_IRQON };
static inline void PpuPut(u8 v) { hw_spend(5); hw_write(PPUDATA, v); }      /* with the dex and bne of a loop, or the like */
static inline void PpuByte(u8 v) { hw_write(PPUDATA, v); }                  /* where the cycles are counted beside it */
static inline void PpuAt(u16 a) { hw_write(PPUADDR, (u8)(a >> 8)); hw_write(PPUADDR, (u8)a); }
/* F:FE80. Code in another program bank is called through this, and F:FBC0 changes the bank for data. The C has no banks, but
 * the original switches the blank interrupt off for the change and on again after it, and that is kept: if the blank has begun
 * and nobody has read $2002 since, switching it on is one more interrupt. Loading a screen gets several per blank that way, and
 * the sign before the title counts three frames in one. The numbers are the cycles of the original's instructions in between. */
static inline void BlankOffOn(int between) { hw_write(PPUCTRL, PpuCtrl & 0x7F); hw_spend(between); hw_write(PPUCTRL, PpuCtrl); }
static inline void FarIn(void) { hw_spend(15); BlankOffOn(55); hw_spend(14); }
static inline void FarOut(void) { hw_spend(11); BlankOffOn(55); hw_spend(6); }
#define Far(call) do { FarIn(); call; FarOut(); } while (0)
static inline int Cross(u16 base, u8 index) { return ((base & 0xFF) + index) >> 8; }             /* an indexed read that leaves its page takes a cycle more */
static inline void DataBank(void) { hw_spend(16); BlankOffOn(30); hw_spend(10); }                 /* F:FBC0 */

enum { SPEED_MAX = 69, PATHS = 14 };
enum { TILE_KICKBACK = 0x23, TILE_RIGHT_OUTLANE = 0x25, TILE_LEFT_INLANE = 0x5D, TILE_RIGHT_INLANE = 0x5E };

/* math.c */
u8 NextRandom(void);
u8 QuarterAngle(u16 vx, u16 vy);
u8 VelocityAngle(int b);
void VelocityToSpeed(int b);
void AngleToVelocity(int b);
void PushDown(int b, u8 amount);
void PushRight(int b, u8 amount);
void PushLeft(int b, u8 amount);
void RollRight(int b, u8 amount);
void RollLeft(int b, u8 amount);
void GravityStep(int b);
/* walls.c */
void HitWallType(int b, u8 type);
int BounceOffWall(int b, int quadrant);
/* walk.c */
void WalkBall(int b);
void FreeStuckBall(int b);
void MarkFreeMove(int b, u8 tile);
void MarkHit(int b, u8 tile);
int ResolveHit(int b);
void RestoreStartPosition(int b);
/* rails.c */
void SetRailPos(int b, u8 pos);
void RailVelFromSpeed(int b);
void NegateRailVel(int b);
void LeaveRail(int b, u8 angle);
void PushSpinner(int b, int spinner);
bool RampGuardBlocks(void);
void RideRail(int b, int path);
/* rules.c */
void AddScore(int pair, u8 amount);
void AddSpeed(u8 amount);
void ShowMessage(u8 id);
void HitLight(u8 colours, int light);
int HitGearTarget(u8 two);
void LightNextTarget(void);
void ScorePopup(u8 kind, u8 x, u8 y);
void StartLock(u8 phase);
void Say(u8 speech);
void RepairFlippers(void);
void ResetJackpot(void);
void MessageForPlayer(void);
void DrainBall(int b);
void ClearFrameScore(void);
void BankFrameScore(void);
void SpinSpinners(void);
/* balls.c, flippers.c, plunger.c, camera.c */
void UpdateBalls(void);
bool CollideBalls(void);
void PlaceBallAtPlunger(int b, u8 gone);
void EnterStage(void);
void UpdateFlippers(void);
void UpdatePlunger(void);
void CameraDown(void);
void CameraUp(void);
bool FollowBall(void);
void NudgeTable(void);
void GrowJackpot(void);
void UpdateLamps(void);
void DrawLamps(void);
void PlayFrame(void);

/* ---- screen.c: the picture unit, the picture banks, the splits of the picture ---- */
#define Colours (&ram[0x38F])                           /* 32 colours: 4 background palettes, 4 for sprites */
#define PlungerDial (&ram[0x700])                       /* 64 bytes: the picture sent into the sprite tiles each frame */
#define TextTiles (&ram[0x610])                         /* the display under the table, 7 wide: rows at +0, +7, +14, +21 */
enum { PICTURE_ON = 0x1E, NO_LEFT_COLUMN = 0x18 };
void Delay(u8 x, u8 y);
void SetBgBanks(u8 first);
void SetBgBanksNow(u8 first);
void SetSpriteBanks(u8 first);
void SendColours(void);
void SendColourSet(u8 at, u8 set, u8 count);
void ShowPicture(void);
void ShowPictureAt(u8 low);
void HideSprites(u8 from);
void ClearScreens(void);
void StopScreen(void);
void StopAndClear(void);
void StopClearDark(void);
void StartScreen(u8 state);
void StartScreenNarrow(u8 state);
void AllDark(void);
u8 Fade(bool in, u8 next, u8 colours);
void PlayerColour(u8 dark);
void PlayerSpriteColours(void);
void GreySpriteColours(void);
void SetSplitHandler(u8 which);
void SetSplits(void);
void CopySplits(void);
void StartSplits(void);
void PlayPicture(void);
void PickTextHalf(void);
void SendText(void);
void SendDial(void);
void WavySplits(int from);
void ClearTiles(void);
void ClearGameMemory(void);
void ReadPads(void);
void SendTransfer(void);
void PlayNmi(void);
void Irq(void);
void Nmi(void);
void ShakeCamera(void);
void FlashPolice(void);
/* ---- screens.c, stages.c ---- */
void Reset(void);
void OpenBonusCount(void);
void OpenPause(void);
void SetUpTable(void);
void Stars(void);
void GrowStars(u8 clock);
void DrawStars(void);
u8 PrintText(u8 n);
void SignPicture(void);
void StageNmi(u8 state);
void StageAfterPause(void);
void Lightning(void);
void ReadyTiles(void);
void ResetCountSound(void);
void CountSound(void);
void PrintTexts(u8 n, u8 count);
bool Pause(void);
void DrawCursor(void);
/* ---- pictures.c: tile sets and screens out of the ROM ---- */
void LoadTiles(u8 bgBanks, u8 set);
u8 PutPicture(u8 n);
u8 PutPictures(u8 n, u8 count);
void PutTwoPictures(void);
enum { GLYPH_LOW = 0, GLYPH_HIGH = 0xFF, GLYPH_BOTH = 1 };
void LoadGlyphs(u8 n, u8 planes);
void PutTablePicture(void);
/* ---- sprites.c ---- */
void DrawFlippers(void);
void DrawParticles(void);
void DrawPlunger(u8 pull);
void DrawObjects(u8 layer);
void CopyMaskCode(void);
void DrawBallPicture(void);
void MovePictureParts(void);
/* ---- sound.c ---- */
void SoundTick(void);
void SoundFrame(void);
void StartTune(void);
void PlayMusic(u8 n);
void ChangeMusic(void);
bool MusicPlays(void);
void ChooseMusic(void);
void PlaySpeech(u8 state);
/* ---- objects.c ---- */
void UpdateObjects(void);
void OpenStageDoor(void);
void SplintersAt(int which);
/* ---- display.c ---- */
void PickMessageText(void);
void DrawDisplay(void);
#endif
