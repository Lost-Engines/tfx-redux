# Engine thrust in TFX Redux

At 20,000 ft the Redux Eurofighter produces 62.6 kN at Mach 0.4 and 73.3 kN at Mach 0.8 on full dry power. Light all four stages of reheat and those figures rise to 110.3 and 143.8 kN. In the original game the same aircraft gets 109.2 kN dry or 163.8 kN in reheat at either speed.

**Airspeed Thrust** is on by default. Open **Flight menu → Realism** to change it during a flight. Redux saves the choice as `AIRSPEED_THRUST=ON` or `OFF` in `REDUX.CFG` beside the game data. For a single launch, use `--enable-airspeed-thrust` or `--disable-airspeed-thrust`. If both appear, the last one takes effect. Selecting On or Off in the menu makes that the saved choice.

## Where the curves come from

NASA published the dry and full-afterburner thrust tables used in a flight simulator, at six altitudes from sea level to 50,000 ft. We use the shape of each table and scale it to TFX’s own sea-level static ratings. The Eurofighter therefore starts at 120 kN dry and 180 kN in full reheat, the F-117A at 96 kN dry, and the F-22 at 187.2 and 312 kN. All figures are for both engines together. The reference simulator represented an F-16. Applying its curves to the three TFX aircraft is an approximation of how their thrust varies in flight. [NASA TP-1538, table VI(b), p. 93](https://ntrs.nasa.gov/api/citations/19800005879/downloads/19800005879.pdf#page=99) · [NASA’s machine-readable table with the Mach 0 ratings](https://github.com/nasa/simupy-flight/blob/master/NESC_data/All_models/F16_package/F16_S119_source/F16_prop.dml#L280-L326)

Redux interpolates between table entries using altitude and Mach relative to the surrounding air. The published table ends at Mach 1. We hold the last value above that speed for the Eurofighter, the Nighthawk and the F-22 in full reheat. Above 50,000 ft the final altitude column tapers to zero at TFX’s engine cutoff of 20.3 km.

Below reheat the throttle sets a fraction of the available dry thrust. Each afterburner stage adds a quarter of the gap between the dry and full-reheat curves at the current speed and altitude. The F-117A uses only the dry curve. The autopilot uses the available maximum from the working engines when it estimates climb rate. Arcade and Simple under manual control have their own target-speed model.

## Supercruise and the Nighthawk’s top speed

The TFX manual gives the F-22 a supercruise speed of Mach 1.58. The USAF describes the production Raptor as capable of more than Mach 1.5 without afterburner. Holding dry thrust at the last F-16 table entry left the Redux aircraft at Mach 1.20 at 10,000 m. At that height TFX’s airframe needs about 137 kN to hold Mach 1.58. Redux now increases the available dry thrust smoothly from its Mach 1 value to 1.72 times that value at Mach 1.58, then holds it there. The factor is calibrated to the game’s airframe. Public F119 thrust measurements for those conditions were unavailable to us. [TFX manual, printed p. 68](https://github.com/Lost-Engines/tfx-reverse/blob/master/literature/TFX%20Tactical%20Fighter%20Experiment%20Manual%20%28Ocean%29%281994%29_text.pdf) · [USAF Raptor fact sheet](https://www.holloman.af.mil/About/Fact-Sheets/Display/Article/164273/f-22a-raptor/)

The manual gives the F-117A a maximum level speed of Mach 0.85. The USAF describes it as high subsonic. TFX originally starts increasing drag from compressibility at Mach 0.95 on all three aircraft. For the Nighthawk, Redux starts that rise at Mach 0.78 and reaches the original full drag increment at Mach 0.95. Its engines keep their 96 kN combined static rating. Speed in a dive still follows the forces on the aircraft. The drag change applies with either engine setting. [TFX manual, printed p. 65](https://github.com/Lost-Engines/tfx-reverse/blob/master/literature/TFX%20Tactical%20Fighter%20Experiment%20Manual%20%28Ocean%29%281994%29_text.pdf) · [USAF F-117 characteristics, p. 60](https://www.arnold.af.mil/Portals/49/documents/AFD-100322-069.pdf#page=68)

These are calculated steady level speeds in still air at full dry power with Airspeed Thrust enabled, half internal fuel, no stores and neutral F-22 nozzles.

| Altitude | F-22 (Mach) | F-117A (Mach) |
| --- | ---: | ---: |
| Sea level | 1.046 | 0.833 |
| 6,000 m | 1.278 | 0.848 |
| 10,000 m | 1.590 | 0.850 |
| 12,000 m | 1.552 | 0.841 |

To reproduce the table, run `./build/flight_envelope_probe /path/to/TFX.DAT` with the September 1994 game data. The probe balances lift, drag and pitch moment at each speed. It also checks that the F-22 can accelerate through the intervening Mach numbers and that the F-117 has too little thrust to sustain Mach 1 at each 100 m interval from sea level to 20 km.

## Cruise and acceleration

We trimmed each aircraft for straight, level flight in still air at 6,000 m, with half its internal fuel, no external stores, and gear, flaps and airbrakes retracted. The first two columns show the cockpit RPM indication and fuel flow required for 400 knots true airspeed. The acceleration columns give the time from 350 to 450 knots at that same altitude and fixed weight. Each pair reads **original thrust → airspeed thrust**. Both runs use Redux fuel flow and capacity.

| Aircraft | Cruise RPM | Cruise fuel, kg/h | Full dry power, seconds | Full reheat, seconds |
| --- | ---: | ---: | ---: | ---: |
| Eurofighter | 63.2% → 65.1% | 1,866 → 2,216 | 6.3 → 10.4 | 4.1 → 5.2 |
| F-117A | 67.4% → 71.7% | 1,599 → 2,163 | 12.9 → 23.4 | — |
| F-22 | 63.6% → 65.6% | 2,524 → 3,258 | 6.3 → 10.6 | 3.6 → 4.7 |

We used the September 1994 retail aircraft data and the Redux atmosphere, engine, lift and drag routines. The clean test weights were 12,250 kg, 17,881 kg and 19,100 kg respectively. For each speed we solved for level flight and pitch trim, then integrated the time taken to gain speed from the excess thrust. Doubling the number of speed intervals from 1,000 to 2,000 gave the same times to the tenth of a second shown here. For endurance we held 400 knots and re-trimmed as fuel burned off. [Endurance with and without the Eurofighter’s wing tanks](fuel.md)
