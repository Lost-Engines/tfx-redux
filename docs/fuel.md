# Fuel in TFX Redux

Each aircraft has its own fuel schedule, shared across all four flight modes. These figures are for both engines together at sea level, in kilograms per simulation hour.

| Aircraft | Idle | Full dry power | Full afterburner |
| --- | ---: | ---: | ---: |
| Eurofighter | 1,260 | 9,504 | 31,104 |
| F-117A | 621 | 7,021 | — |
| F-22 | 1,249 | 16,885 | 45,513 |

**Eurofighter.** EUROJET publishes a range for specific fuel consumption at each engine rating. Redux uses the midpoint at both full dry power and full reheat. Idle retains TFX’s estimate. [EJ200 specifications, page 2](https://www.eurojet.de/wp-content/uploads/EUJ_Factsheet_A4_Ansicht.pdf)

**F-117A.** The Air Force uses the related F404-GE-400 as a proxy for the Nighthawk’s engine. Redux uses its idle, approach, intermediate and military-power measurements. The two middle points sit at the corresponding fractions of measured thrust between idle and military power. The Nighthawk has no afterburner. [US Department of Transportation report, table 30](https://rosap.ntl.bts.gov/view/dot/8981/dot_8981_DS1.pdf)

**F-22.** The three reference points come from the Nellis engine-test permit. They are the permitted static fuel-flow limits for the F119. [Nellis permit, table VI-B-3](https://www.clarkcountynv.gov/assets/documents/government/departments/environment_and_sustainability/division_of_air_quality/permitting/00114-20220224-per.pdf)

Redux interpolates between those settings. Each of the four afterburner stages adds a quarter of the difference between maximum dry and full reheat. Fuel use above idle falls with TFX’s altitude correction. Cruise consumption and range are estimates from the game’s flight model.

As a check, we trimmed each aircraft for level flight at 400 knots true airspeed and 6,000 metres in still air, with gear and flaps up. On internal fuel, Redux gives **2 h 09 min** for the Eurofighter, **4 h 59 min** for the F-117A and **3 h 54 min** for the F-22. With both wing tanks the Eurofighter reaches **2 h 49 min** at the same speed. These times run to fuel exhaustion and exclude takeoff, climb and reserves.

## Eurofighter wing tanks

The arming screen fits the tanks as a pair. Each holds 1,000 litres. With a fuel density of 0.80 kg per litre, the pair adds **1,600 kg**, bringing the Eurofighter’s total from **4,000 to 5,600 kg**. Ground service fills the selected loadout. External fuel is used first, so jettisoning empty tanks preserves the remaining internal fuel. Internal fuel capacities, tank mass and tank drag come from TFX. [GE’s Typhoon tank, page 3](https://www.geaerospace.com/sites/default/files/structures-brochure.pdf)
