#include "sounds.h"
#include "buzzer.h"
#include "circus.h"

/*
 * Each step is hertz, milliseconds held, milliseconds of gap.
 * A piezo only makes one pitch at a time, so a slur is a short run of
 * steps, and a rasp is two nearby pitches traded quickly.
 */

#define N(hz, hold, gap) { (uint16_t)(hz), (uint16_t)(hold), (uint16_t)(gap) }

/*
 * Common cuckoo. The real song is two pure whistles a minor third apart,
 * the first higher, about a quarter note each. Field pitch sits near
 * 670 Hz then 550 Hz. Tripled here so the ceramic can sing it.
 */
static const tone_t cuckoo[] = {
  N(2010, 180, 30),
  N(1650, 240, 520)
};

/*
 * Black-capped chickadee, the "fee-bee" song, not the chick-a-dee call.
 * Two clear whistles, the second lower by about a whole tone, near
 * 3.8 kHz then 3.2 kHz.
 */
static const tone_t chickadee[] = {
  N(3800, 280, 60),
  N(3200, 360, 480)
};

/*
 * Northern cardinal. The "cheer" song is a loud slurred whistle, repeated,
 * falling through the 2–4 kHz band. Each cheer is three steps of that fall.
 */
static const tone_t cardinal[] = {
  N(3600, 70, 0), N(3100, 70, 0), N(2600, 90, 160),
  N(3600, 70, 0), N(3100, 70, 0), N(2600, 90, 160),
  N(3600, 70, 0), N(3100, 70, 0), N(2600, 110, 280)
};

/*
 * American robin. A carol is a short string of whistled notes around
 * 2–3.5 kHz, then a pause, then a different string. Two phrases stand in
 * for the rambling song.
 */
static const tone_t robin[] = {
  N(2470, 90, 20), N(2940, 90, 20), N(3300, 110, 20), N(2770, 90, 200),
  N(2620, 90, 20), N(2200, 90, 20), N(3110, 110, 20), N(3490, 140, 360)
};

/*
 * Mourning dove. Five low coos: a long rising one, then three shorter.
 * The bird sits near 400–700 Hz. One octave up keeps the shape and
 * still moves the piezo.
 */
static const tone_t dove[] = {
  N(880, 180, 20), N(1170, 260, 20), N(780, 160, 140),
  N(740, 180, 120), N(700, 200, 420)
};

/*
 * Common loon, the wail. A slow climb, a long high hold, then a settle.
 * The wild rise is the part people recognize.
 */
static const tone_t loon[] = {
  N(880, 140, 0), N(1100, 140, 0), N(1400, 140, 0),
  N(1760, 160, 0), N(2090, 420, 0), N(1560, 280, 480)
};

/*
 * Barred owl. "Who cooks for you." Four hoots, a gap, then four more,
 * the last one stretched. Real pitch is a few hundred hertz; this is
 * up an octave so the pattern is audible.
 */
static const tone_t owl[] = {
  N(660, 140, 40), N(660, 140, 40), N(880, 200, 180),
  N(660, 120, 40), N(660, 120, 40), N(660, 120, 30),
  N(990, 160, 0), N(780, 280, 400)
};

/*
 * Laughing kookaburra. A chuckle that breaks into a loud descending laugh,
 * the notes getting lower and a little longer.
 */
static const tone_t kookaburra[] = {
  N(1980, 55, 15), N(1980, 55, 15), N(1980, 55, 15), N(1980, 55, 40),
  N(1760, 60, 15), N(1760, 60, 15), N(1760, 60, 30),
  N(1480, 70, 15), N(1480, 70, 15), N(1480, 70, 30),
  N(1240, 80, 15), N(1240, 80, 15), N(1240, 90, 30),
  N(1040, 90, 20), N(1040, 100, 280)
};

/*
 * Red-tailed hawk. This is the scream movies put in an eagle's mouth.
 * It falls about an octave and stays harsh. Trading two close pitches
 * is as close as one square wave can get to that rasp.
 */
static const tone_t hawk[] = {
  N(2800, 35, 0), N(2500, 35, 0), N(2400, 35, 0), N(2100, 35, 0),
  N(2000, 40, 0), N(1760, 40, 0), N(1660, 45, 0), N(1480, 45, 0),
  N(1400, 50, 0), N(1240, 70, 0), N(1100, 160, 360)
};

/*
 * Eastern whip-poor-will. Three syllables, the last one punched,
 * repeated without much rest. The accent on "will" is the whole song.
 */
static const tone_t whippoorwill[] = {
  N(2480, 70, 25),
  N(1760, 80, 20),
  N(2960, 180, 220)
};

/* Plain beep, a phone-ish two-tone siren, a doorbell, and a pager burst. */
static const tone_t beep[] = {
  N(2400, 160, 160)
};

static const tone_t siren[] = {
  N(700, 40, 0), N(1000, 40, 0), N(1400, 40, 0), N(1800, 40, 0),
  N(2300, 40, 0), N(2800, 40, 0), N(3200, 50, 0),
  N(2800, 40, 0), N(2300, 40, 0), N(1800, 40, 0), N(1400, 40, 0),
  N(1000, 40, 0), N(700, 50, 80)
};

static const tone_t doorbell[] = {
  N(1568, 280, 30),
  N(1175, 460, 360)
};

static const tone_t pager[] = {
  N(2730, 70, 50), N(2730, 70, 50), N(2730, 70, 280)
};

typedef struct {
  const tone_t *notes;
  uint16_t len;
  const char *name;
  uint8_t bird;
} sound_t;

static const sound_t catalog[] = {
  { cuckoo, (uint16_t)(sizeof(cuckoo) / sizeof(cuckoo[0])), "CUCKOO", 1 },
  { chickadee, (uint16_t)(sizeof(chickadee) / sizeof(chickadee[0])), "CHICKADEE", 1 },
  { cardinal, (uint16_t)(sizeof(cardinal) / sizeof(cardinal[0])), "CARDINAL", 1 },
  { robin, (uint16_t)(sizeof(robin) / sizeof(robin[0])), "ROBIN", 1 },
  { dove, (uint16_t)(sizeof(dove) / sizeof(dove[0])), "DOVE", 1 },
  { loon, (uint16_t)(sizeof(loon) / sizeof(loon[0])), "LOON", 1 },
  { owl, (uint16_t)(sizeof(owl) / sizeof(owl[0])), "OWL", 1 },
  { kookaburra, (uint16_t)(sizeof(kookaburra) / sizeof(kookaburra[0])), "KOOKABURRA", 1 },
  { hawk, (uint16_t)(sizeof(hawk) / sizeof(hawk[0])), "HAWK", 1 },
  { whippoorwill, (uint16_t)(sizeof(whippoorwill) / sizeof(whippoorwill[0])), "WHIPPOOR", 1 },
  { beep, (uint16_t)(sizeof(beep) / sizeof(beep[0])), "BEEP", 0 },
  { siren, (uint16_t)(sizeof(siren) / sizeof(siren[0])), "SIREN", 0 },
  { doorbell, (uint16_t)(sizeof(doorbell) / sizeof(doorbell[0])), "DOORBELL", 0 },
  { circus_theme, 0, "CIRCUS", 0 },
  { pager, (uint16_t)(sizeof(pager) / sizeof(pager[0])), "PAGER", 0 }
};

static uint8_t clamp(uint8_t index)
{
  if (index >= (uint8_t)(sizeof(catalog) / sizeof(catalog[0]))) {
    return 0U;
  }
  return index;
}

uint8_t sounds_count(void)
{
  return (uint8_t)(sizeof(catalog) / sizeof(catalog[0]));
}

const char *sounds_name(uint8_t index)
{
  return catalog[clamp(index)].name;
}

uint8_t sounds_is_bird(uint8_t index)
{
  return catalog[clamp(index)].bird;
}

void sounds_play(uint8_t index, uint8_t loop)
{
  const sound_t *sound = &catalog[clamp(index)];
  uint16_t len = sound->len;

  if (sound->notes == circus_theme) {
    len = circus_theme_len;
  }
  buzzer_play(sound->notes, len, loop);
}
