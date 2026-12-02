# Fuel in TFX Redux

All four flight modes use the same fuel capacities and engine ratings. Fuel flow is given for both engines together at sea level, in kilograms per simulation hour.

| Aircraft | Internal fuel (kg) | Idle (kg/h) | Full dry power (kg/h) | Full afterburner (kg/h) |
| --- | ---: | ---: | ---: | ---: |
| Eurofighter | 4,500 | 1,260 | 9,504 | 31,104 |
| F-117A | 8,546 | 621 | 7,021 | — |
| F-22 | 8,200 | 1,249 | 16,885 | 45,513 |

**Eurofighter.** The internal load uses the Australian Strategic Policy Institute’s estimate of 9,920 lb, rounded to 4,500 kg. For full dry power and full reheat, Redux uses the midpoint of EUROJET’s published consumption range at each rating. Idle retains TFX’s estimate. [ASPI Typhoon assessment, page 58](https://s3-ap-southeast-2.amazonaws.com/ad-aspi/import/ASPI_A_Big_Deal.pdf#page=64) · [EJ200 specifications, page 2](https://www.eurojet.de/wp-content/uploads/EUJ_Factsheet_A4_Ansicht.pdf)

**F-117A.** The USAF fuel-system diagram gives 18,840 lb of JP-8, or 8,546 kg. The Air Force uses the related F404-GE-400 as a proxy for the Nighthawk’s engine. Redux uses its idle, approach, intermediate and military-power measurements. The two middle points sit at the corresponding fractions of measured thrust between idle and military power. The Nighthawk has no afterburner. [USAF F-117A fuel-system diagram](https://www.0x4d.net/files/AF1/R11%20Segment%2012.pdf) · [US Department of Transportation report, table 30](https://rosap.ntl.bts.gov/view/dot/8981/dot_8981_DS1.pdf)

**F-22.** The USAF gives the production Raptor an internal capacity of about 8,200 kg. The three engine ratings use the static fuel-flow limits in the Nellis F119 engine-test permit. [USAF F-22 fact sheet](https://www.jble.af.mil/Portals/46/F-22%20Fact%20Sheet.pdf#page=3) · [Nellis permit, table VI-B-3](https://www.clarkcountynv.gov/assets/documents/government/departments/environment_and_sustainability/division_of_air_quality/permitting/00114-20220224-per.pdf)

Redux interpolates between those settings. Each of the four afterburner stages adds a quarter of the difference between maximum dry and full reheat. Fuel use above idle falls with TFX’s altitude correction. Cruise consumption and range are estimates from the game’s flight model.

At 400 knots true airspeed and 6,000 metres, the Eurofighter can hold level flight for **2 h 02 min** on internal fuel, the F-117A for **3 h 57 min** and the F-22 for **2 h 31 min**. With both wing tanks the Eurofighter reaches **2 h 32 min**. These are still-air estimates with the gear and flaps up, from full tanks to exhaustion. Switching off Airspeed Thrust gives **2 h 25 min**, **5 h 20 min** and **3 h 15 min** respectively, or **3 h 04 min** in the Eurofighter with tanks. The same speed requires less throttle with the original thrust model. [Cruise throttle, fuel flow and test conditions](thrust.md#cruise-and-acceleration)

## Eurofighter wing tanks

The arming screen fits the tanks as a pair. Each holds 1,000 litres. With a fuel density of 0.80 kg per litre, the pair adds **1,600 kg**, bringing the Eurofighter’s total from **4,500 to 6,100 kg**. Ground service fills the selected loadout. External fuel is used first, so jettisoning empty tanks preserves the remaining internal fuel. The tanks’ empty mass and drag use TFX’s store data. [GE’s Typhoon tank, page 3](https://www.geaerospace.com/sites/default/files/structures-brochure.pdf)
