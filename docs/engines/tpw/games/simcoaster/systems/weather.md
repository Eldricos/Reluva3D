# SimCoaster: weather

> **Status:** partial · **Code:** `src/engines/tpw/park/visitors.cpp`, `src/engines/tpw/ui/park_screen.cpp` · **Checked against:** the worlds' and general settings, the weather's pictures · **Confidence:** guessed unless marked

## Overview

A park has weather: fine, a heatwave, rain, a storm or snow. Each
world's settings give its seasons' chances of each, the general
settings what each does to the visitors and how many come, and each
attraction how much more or less it's wanted in it. Its pictures,
`generic/weather/` (`Raindrop.tga`, `snow.tga`, `lightning.tga`, and
smaller ones in `sweather/`), show it falling. The first recording's
park is fine throughout; the second's rains for a spring.

## How it works

### Its chances

A world's `Standard.sam` gives four seasons' chances, in percent, of a
heatwave, rain, a storm and snow (`Seasons[n].PercentageChanceForRain`
and the like); Land of Invention's: snow 25 in the first, rain 30 in the
second, a heatwave 20 in the third, a storm 15 in the fourth, and
otherwise fine. The seasons are winter from December, spring from
March, summer from June and autumn from September, and a season's
weather holds through it: the second recording's Land of Invention
rains without a break from 1 March to about 1 June 2003 (`ch013`), its
spring's 30% chance taken *(inferred)*. The third recording's Arabian
Nights storms from 1 September to the end of November 2001 and again in
autumn 2003, and has heatwaves from 1 June in 2002, 2004 and 2006 but
not in 2005 (`ch016` 1:12 to 8:13, 30:51 to 38:00, 64:00): each season
rolled again, on its first month's first, and held through it
*(confirmed)*. Reluva rolls the weather as the
park opens and on the first of each season's first month.

### What it does

- **Who comes:** the general settings' `Arrival.RainPercentageModifier`
  (90), `Storm` (80), `Snow` (75) and `Heatwave` (120) scale how many
  visitors a park draws ([park.md](park.md#visitors)).
- **Those out in it:** every `PeepInfo.WeatherModifierFrequency` days
  (4, "modifiers get applied once every X days", the settings say), each
  visitor not inside an attraction has their happiness, thirst and hunger
  changed by their generation's `PeepHappinessWeatherEffects`,
  `PeepThirstWeatherEffects` and `PeepHungerWeatherEffects` (a
  grandparent's happiness −3 in snow, a child's +1; thirst +2 in a
  heatwave) *(inferred)*. An umbrella saves `UmbrellaModifier` (1)
  unhappiness.
- **What they choose:** an attraction's `WeatherModifier` percentages
  scale how much it's wanted ([visitors.md](visitors.md#what-they-choose)):
  the umbrella shop's 250 in rain, 5 in a heatwave.

### How it looks

The weather shows in the HUD, an icon left of the compass, at (487, 6),
64 square at 640 × 480: `ui/heatwave.MD2`, whose four meshes are a
heatwave's sun, rain's cloud, snow and a storm's (`heatwave`, `rain`,
`snow`, `storm`). The second recording's rain shows the cloud with its
drops from March to the end of May 2003, and nothing once it's fine in
June (`ch013` 64:20 to 70:40) *(confirmed)*; the third's storm shows
a grey cloud with a yellow bolt, its heatwave a large yellow sun, from
their seasons' firsts to their ends (`ch016` 1:12, 30:51) *(confirmed)*;
snow's, by its mesh's name, *(inferred)*: none is seen.

Nothing falls over that rain *(confirmed)*: not a streak in six minutes
of it, over the park seen from above, at the "High" graphics quality,
nor is the park darkened (`ch013` 64:20 to 70:10); nor over the third
recording's storm, six minutes of it from above: no streak, no bolt,
no flash (`ch016` 1:12 to 8:12) *(confirmed)*. Its rides run on
through it. Whether rain falls seen nearer the ground isn't seen.
Reluva draws none in rain or a storm; over snow, flakes drifting down,
each one of the four of `snow.tga` *(guessed)*.

## In Reluva

`Park` reads the chances and effects, rolls the weather and applies it
(`Park::weather`); `ParkScreen` draws it over the park.
`reluva-tool tpw park-shot ... -weather <fine|heatwave|rain|storm|snow>`
sets it. The unit tests (`tpw.unit.park`) open a park in a January whose
only weather is snow, and count the visitors it draws; and run a park
from its winter's snow into a spring of rain to the end of May, and a
fine summer.

## Sources and checks

- **Where the facts come from:** the worlds' and general settings, and
  their comments; the weather's pictures.
- **How it was checked:** `park-shot` in each weather; the seasons
  against the second recording's spring of rain; `park-shot -weather
  rain`'s icon beside `ch013` 65:00, within a pixel or two.

## Open questions

- Whether a season's weather is ever rolled again within it, and how
  fast it changes (`Weather.SpeedOfChange`); `WeatherEffects`' qualities,
  lightning countdown and thunder.
- Whether the game draws rain, snow and lightning at all, and if so
  when: nearer the ground, at other graphics qualities; and with what
  of the pictures (`Raindrop.tga` has no alpha). Snow's icon and look.
- Heatwaves' look over the park; balloons given up for umbrellas
  (`DiscardBalloonPctModifier`); shelter (`UsageInfo.ISIndoors`).
