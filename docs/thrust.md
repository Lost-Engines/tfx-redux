# Engine thrust in TFX Redux

At 20,000 ft the Redux Eurofighter produces 62.6 kN at Mach 0.4 and 73.3 kN at Mach 0.8 on full dry power. Light all four stages of reheat and those figures rise to 110.3 and 143.8 kN. In the original game the same aircraft gets 109.2 kN dry or 163.8 kN in reheat at either speed.

**Airspeed Thrust** is on by default. Open **Escape → Realism** to change it during a flight. Redux saves the choice as `AIRSPEED_THRUST=ON` or `OFF` in `REDUX.CFG` beside the game data. For a single launch, use `--enable-airspeed-thrust` or `--disable-airspeed-thrust`. If both appear, the last one takes effect. Selecting On or Off in the menu makes that the saved choice.

## Where the curves come from

NASA published the dry and full-afterburner thrust tables used in a flight simulator, at six altitudes from sea level to 50,000 ft. We use the shape of each table and scale it to TFX’s own sea-level static ratings. The Eurofighter therefore starts at 120 kN dry and 180 kN in full reheat, the F-117A at 96 kN dry, and the F-22 at 187.2 and 312 kN. All figures are for both engines together. The reference simulator represented an F-16. Applying its curves to the three TFX aircraft is an approximation of how their thrust varies in flight. [NASA TP-1538, table VI(b), p. 93](https://ntrs.nasa.gov/api/citations/19800005879/downloads/19800005879.pdf#page=99) · [NASA’s machine-readable table with the Mach 0 ratings](https://github.com/nasa/simupy-flight/blob/master/NESC_data/All_models/F16_package/F16_S119_source/F16_prop.dml#L280-L326)

Redux interpolates between table entries using altitude and Mach relative to the surrounding air. Above Mach 1 it holds the last tabulated value at that altitude. Airframe drag still varies with speed. Above 50,000 ft we taper the last altitude column to zero at TFX’s engine cutoff of 20.3 km. Supersonic acceleration and high-altitude climb are consequently estimates with particularly limited data.

Below reheat the throttle sets a fraction of the available dry thrust. Each afterburner stage adds a quarter of the gap between the dry and full-reheat curves at the current speed and altitude. The F-117A uses only the dry curve. The autopilot uses the available maximum from the working engines when it estimates climb rate. Arcade and Simple under manual control have their own target-speed model.

## Cruise and acceleration

We trimmed each aircraft for straight, level flight in still air at 6,000 m, with half its internal fuel, no external stores, and gear, flaps and airbrakes retracted. The first two columns show the cockpit RPM indication and fuel flow required for 400 knots true airspeed. The acceleration columns give the time from 350 to 450 knots at that same altitude and fixed weight. Each pair reads **original thrust → airspeed thrust**. Both runs use Redux fuel flow and capacity.

| Aircraft | Cruise RPM | Cruise fuel, kg/h | Full dry power, seconds | Full reheat, seconds |
| --- | ---: | ---: | ---: | ---: |
| Eurofighter | 63.2% → 65.1% | 1,866 → 2,216 | 6.3 → 10.4 | 4.1 → 5.2 |
| F-117A | 67.4% → 71.7% | 1,599 → 2,163 | 12.9 → 23.4 | — |
| F-22 | 63.6% → 65.6% | 2,524 → 3,258 | 6.3 → 10.6 | 3.6 → 4.7 |

We used the September 1994 retail aircraft data and the Redux atmosphere, engine, lift and drag routines. The clean test weights were 12,250 kg, 17,881 kg and 19,100 kg respectively. For each speed we solved for level flight and pitch trim, then integrated the time taken to gain speed from the excess thrust. Doubling the number of speed intervals from 1,000 to 2,000 gave the same times to the tenth of a second shown here. For endurance we held 400 knots and re-trimmed as fuel burned off. [Endurance with and without the Eurofighter’s wing tanks](fuel.md)
