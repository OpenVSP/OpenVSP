---
title:  'Parasite Drag'
---

The Parasite Drag tool estimates the zero-lift friction, form and interference drag of a model by a component buildup.
Each component's wetted area is multiplied by the friction coefficient of a flat plate of the component's length, by a
form factor for its shape, and by an interference factor for its surroundings.  Allowances for excrescences such as
antennas, leaks and gaps are added on top.  The result is a drag area and a drag coefficient for each component and for
the whole model.  Wave drag is not included; the [Wave Drag](WaveDrag.md) tool estimates it.
Figure 1 shows the screen.

| Topic                                                              | Where                          |
|:-------------------------------------------------------------------|:-------------------------------|
| [Quick Start](#quick-start)                                        |                                |
| [How the Drag Is Built Up](#how-the-drag-is-built-up)              |                                |
| [Overview Tab](#overview-tab)                                      | Overview tab                   |
| [Component Table](#component-table)                                | Component table                |
| [Grouping](#grouping)                                              | Group column                   |
| [Sub-Surfaces](#sub-surfaces)                                      | Component table, expanded      |
| [Excrescences](#excrescences)                                      | Excrescence tab                |
| [Running and Exporting](#running-and-exporting)                    | Execute area                   |
| [Choosing Settings](#choosing-settings)                            |                                |
| [Skin Friction Equations](#skin-friction-equations)                | Turb. Cf Eqn, Lam. Cf Eqn      |
| [Compressibility Corrections](#compressibility-corrections)        | Compressibility                |
| [Form Factor Equations](#form-factor-equations)                    | FF Equation column             |
| [Atmosphere Models](#atmosphere-models)                            | Atmosphere                     |
| [Scripting](#scripting)                                            |                                |
| [References](#references)                                          |                                |

![Figure 1. Parasite Drag screen](images/ParasiteDrag_screen.png "Figure 1. Parasite Drag screen")

*Figure 1. The Parasite Drag screen after a run on a fuselage, a wing, a pod and a tail.*

## Quick Start

1. Choose the Geometry Set to analyze and the Model Length Unit the model is drawn in.
2. Under Reference Area, choose From Model and pick the reference wing, or choose Manual and enter Sref.
3. Under Flow Condition, enter the speed and altitude.
4. Leave the friction equations at their defaults.  Above about Mach 0.4, set Compressibility to Van Driest II.
5. Press Calculate CD0.
6. In the component table, choose each component's form factor equation, percent laminar flow and interference factor.
   The results follow as you type.
7. Add excrescences on the Excrescence tab.
8. Press Export to *.csv to save the table.

## How the Drag Is Built Up

### Drag area and drag coefficient

A component's drag area $f$ is the drag divided by the dynamic pressure.  It is

$$
f = S_{wet}\,C_f\,FF\,Q
$$

where $S_{wet}$ is the wetted area, $C_f$ the friction coefficient, $FF$ the form factor and $Q$ the interference
factor.  With $S_{ref}$ the reference area, the drag coefficient is

$$
C_D = \frac{f}{S_{ref}}
$$

The total is the sum over the components and the excrescences.

### Wetted area

The wetted areas are the trimmed areas computed by CompGeom for the chosen set: area buried inside another component
does not count.  A propeller disk or a ground plane has no wetted area and no drag.  A negative volume has the area of
the walls it cuts.

### Reference length

The Reynolds number and the form factor of a component use its reference length, $L_{ref}$.

- For a wing, a propeller blade, a Body of Revolution, or another component of the wing type, it is the mean
  aerodynamic chord.
- For a body it is the straight-line distance between the centers of its first and last cross sections, without the end
  caps.

A component with no length of its own kind uses the other, and one with neither uses 1.

Each surface of a component has its own reference length, Reynolds number, friction coefficient and form factor, and the
component's drag is the sum of its surfaces'.  The component's own row shows the length, Reynolds number and thickness
or fineness ratio of its first surface, and the Cf and FF its surfaces average to, so that $S_{wet}\,C_f\,FF\,Q$ is
still its drag area.  A Manual form factor on the component's row is used for all of its surfaces.

### Thickness ratio and fineness ratio

A wing's form factor depends on its thickness ratio, $t/c$.  This is the average of the thickness ratios of its
sections, weighted by planform area, so a thick root that covers little area has little effect.

A body's form factor depends on its fineness ratio, $l/d$, where $l$ is the reference length.  The diameter $d$ is that
of the circle with the body's largest cross section area, $A_{max}$:

$$
d = 2\sqrt{\frac{A_{max}}{\pi}}
$$

The area is that of the tessellated cross section.  With few points around the body it is low, and $l/d$ reads a few
percent high; raise Num_W on the component's Gen tab to reduce this.

### Reynolds number and laminar flow

With $V$ the speed and $\nu$ the kinematic viscosity, the Reynolds number of a component is

$$
Re = \frac{V\,L_{ref}}{\nu}
$$

A component with no laminar flow has the friction of a plate that is turbulent from its leading edge.  When a fraction
$x$ of the length is laminar, the turbulent friction of that first part is taken out and its laminar friction put in:

$$
C_f = C_{f,turb}(Re) - x\,C_{f,turb}(x\,Re) + x\,C_{f,lam}(x\,Re)
$$

Figure 2 shows the result.  At very low Reynolds number the turbulent equations fall below the laminar one, so the
turbulent friction is never taken to be less than the laminar friction.  A laminar run whose own Reynolds number is
below 1000 is ignored.  At 100% the whole plate is laminar, whatever its Reynolds number.

![Figure 2. Laminar flow](images/ParasiteDrag_laminar.png "Figure 2. Laminar flow")

*Figure 2. Friction coefficient of a plate with part of its length laminar, from the Blasius and Schlichting equations.*

## Overview Tab

### Geometry

Geometry Set or Mode chooses the components.  A Mode applies its settings to the model when Calculate CD0 is pressed,
then uses the Mode's normal set; the model stays in that Mode.  Model Length Unit is the unit the model is drawn in.
It sets the unit of every length and area in the tool, and with it the Reynolds number, so choose it before reading any
result.  With Unitless, choose Re/L + Mach Control and enter the Reynolds number per model length unit; the other
choices take the unit to be the meter.

### Equation selection

Lam. Cf Eqn and Turb. Cf Eqn choose the friction equations, described under
[Skin Friction Equations](#skin-friction-equations).  Compressibility chooses the correction for Mach number, described
under [Compressibility Corrections](#compressibility-corrections).

### Reference area

Manual uses the Sref entered.  From Model uses the total area of the Ref. Wing chosen, and takes a change to the wing
when Calculate CD0 is pressed.  The reference area affects the drag coefficients only, not the drag areas.

### Flow condition

Atmosphere chooses which quantities are entered.  The others are computed from them and are grayed.

| Atmosphere                  | Entered                                          |
|:----------------------------|:-------------------------------------------------|
| US Standard Atmosphere 1976 | Vinf, Alt, dTemp                                 |
| USAF 1966                   | Vinf, Alt, dTemp                                 |
| Pres + Density Control      | Vinf, Pres, Density                              |
| Pres + Temp Control         | Vinf, Pres, Temp                                 |
| Density + Temp Control      | Vinf, Density, Temp                              |
| Re/L + Mach Control         | Re/L, Mach                                       |

dTemp is added to the atmosphere's temperature.  Wall T is the temperature of the airplane's skin, for the
[compressibility corrections](#wall-temperature) that use one.  Turn it on to enter a temperature; while it is off the
box shows the adiabatic wall temperature.  Gamma, the ratio of specific heats, is entered too, except with the two
atmosphere models when the friction has no correction for Mach number.  Vinf can be entered in ft/s, m/s, mph, km/hr,
KEAS, KTAS or Mach.  The four choices that do not use an altitude leave Alt as it was, and the three that enter
pressure, density or temperature set dTemp to zero.  Density is in slugs per cubic foot when the altitude is in feet,
and in kilograms per cubic meter when it is in meters.

Re/L + Mach Control computes no speed, altitude, temperature, pressure or density.  Their boxes, and their values in
the exported file and the results, are left from before and do not describe the flow.

## Component Table

Each component has a row.  Click its name, marked (+), to show a row for each of its surfaces and sub-surfaces.  The
inputs are on the component's row; the surface rows are grayed.  A [Custom](Custom.md) or DATCOM component is marked
[B] if it is treated as a body or [W] if as a wing, and sub-surfaces are marked [ss].  Components without surfaces,
such as a [Blank](Blank.md), and the [Human](Human.md) are left out.

The toggles in the column headings sort the table: Component in the model's order, Swet and % Total from largest to
smallest.  The table scrolls sideways to show all of its columns.

| Column          | Meaning                                                                                |
|:----------------|:---------------------------------------------------------------------------------------|
| Swet            | Wetted area                                                                            |
| Group           | Component whose row this one is added to; see [Grouping](#grouping)                    |
| FF Equation     | [Form factor equation](#form-factor-equations), or Manual                              |
| FF              | Form factor; entered when FF Equation is Manual                                        |
| Lref            | Reference length                                                                       |
| t/c or l/d      | Thickness ratio of a wing, or fineness ratio of a body                                 |
| Re              | Reynolds number, divided by the power of ten in the heading                            |
| Rough. Ht.      | [Roughness height](#rough-turbulent), in the model length unit; shown with the roughness equations |
| % Lam           | Percent of the length that is laminar, 0 by default                                    |
| Cf (1e-3)       | Friction coefficient, in thousandths                                                   |
| Q               | Interference factor, 0 to 3, 1 by default                                              |
| f               | Drag area                                                                              |
| CD              | Drag coefficient                                                                       |
| % Total         | Share of the total drag, excrescences included                                         |

The inputs in the table belong to the component and are saved with it.  A [Clone](Clone.md) uses its original's, shown
grayed, unless its Parasite Drag option is off.  Its Group is always its own.

## Grouping

Group adds a component's wetted area to the row of one of its ancestors in the Geom Browser.  The area then has the
ancestor's reference length, form factor, laminar flow, interference factor and friction coefficient.  Use it when one
part of the airplane is modeled as several components: a gear pod blended into a fuselage then has the friction
coefficient of the fuselage's length in place of its own.

Ancestors of the other type, wing or body, are grayed.  If the ancestor is itself grouped, the area goes on to the
ancestor's own group.  If it is not in the set being analyzed, the component keeps its own drag.  SELF, the default,
keeps the component on its own.

## Sub-Surfaces

A [sub-surface](SubTab.md) marks a region of a component.  Expand the component's row to choose how the region counts.

- Same as Parent, the default, leaves the region part of its component.
- Separate Treatment gives the region a row of its own, with its own form factor equation, percent laminar flow,
  interference factor and roughness height.  Its reference length, Reynolds number and thickness or fineness ratio stay
  those of the surface it is on.  A roughness height of -1, the default, uses the component's.
- Zero Drag removes the region's area.  Use it for an inlet or exhaust face, or a face where two parts of the
  airplane join.

Area inside several sub-surfaces is counted once.  It has no drag if any of them is Zero Drag.  Otherwise it goes to the
first with Separate Treatment, or stays with the component if there is none.

## Excrescences

An excrescence is drag added to the buildup that does not come from a component's wetted area.  On the Excrescence tab
choose a Type and press Add Excrescence, then set its Name and Value.  Click an excrescence in the list to edit it;
Delete Excrescence removes the selected ones.  They are also listed below the components in the table.

| Type          | Value is                                                                                   |
|:--------------|:-------------------------------------------------------------------------------------------|
| Drag Counts   | Drag coefficient in counts; one count is 0.0001                                            |
| CD            | Drag coefficient                                                                           |
| % of CD_Geom  | Percent of the components' drag                                                            |
| % Margin      | Percent of the total drag, the margin itself included                                      |
| Drag Area, D/q | Drag area, in the square of the model length unit                                         |

A margin of $p$ percent is

$$
C_{D,margin} = \frac{C_{D,sub}}{1 - p/100} - C_{D,sub}
$$

where $C_{D,sub}$ is the drag coefficient of the components and all other excrescences.  A 20% margin therefore adds
25% to the drag below it.  A model can have only one margin.

## Running and Exporting

Calculate CD0 recomputes the geometry and the drag.  After that, the results follow every change to the flow condition,
the equations, the table's inputs and the excrescences.

Press Calculate CD0 again after any change to the model.  Adding, removing or renaming a component, changing its number
of surfaces or sub-surfaces, or choosing another set clears the results.  Reshaping a component does not: the table, and
a reference area taken from the model, stay those of the old shape until then.  The settings are saved with the model,
but the results are not, so press it after opening a file as well.

Export to *.csv writes the main flow quantities, the table, the excrescences and the totals to a file.  Sub-surfaces
with Separate Treatment have rows of their own.  Turn on Export Sub-Components to add a row for every surface and
sub-surface below each component's; the component's row is already their total.

## Choosing Settings

### Friction equation

Schlichting, the default, is a good choice for any airplane.  It agrees with the implicit equations and with the fits of
Spalding-Chi and Schoenherr within about 5% from $Re = 10^5$ to $10^{10}$ (Figure 3, and Figure 4 in more detail).  The
four power laws hold over limited ranges; three of them are 10% or more low by $Re = 10^8$.  Use them only to match an
earlier estimate.

To include the effect of the surface finish, use Roughness Schlichting Avg and enter each component's roughness height.
[Rough turbulent](#rough-turbulent) lists typical heights.

### Compressibility

Use Van Driest II above about Mach 0.4 with the smooth equations.  It is the best general choice:

- It agrees best with the measurements on smooth surfaces under
  [Comparison with measurements](#comparison-with-measurements).  Without heat transfer it is within 9% of every one
  from Mach 0.4 to 4.5, and within 7% of each set on average.
- White and Christoph [2] compared it with a larger collection of measurements on plates.  Without heat transfer its
  error is about 8%, the same as that of Spalding-Chi and White-Christoph, and less than that of Sommer-Short T' and
  Eckert T*.  On cooled plates it is 14%, next to 13% for Spalding-Chi.  Some of those measurements are also used here.
- It takes a wall temperature, and comes closest overall to the measurements on cooled plates and walls from Mach 5.6 to
  7.4.  Those disagree: it is within about 7% of one source on average, and 12% above the other.

Spalding-Chi is the main alternative on cooled walls at hypersonic speed.  Cary and Bertram [34] found it better
than Van Driest II against a larger collection of measurements from Mach 4 to 10.

With Roughness Schlichting Avg, use Hoerner in place of Van Driest II.  It agrees best with the measurements under
[Rough surfaces at high speed](#rough-surfaces-at-high-speed).

The measurements here end at Mach 7.4.  Eckert h* is the only choice that does not treat the air as a perfect gas
(Figure 8).  Near Mach 7 it is 18% to 24% below one source of measurements and 3% above the other, so compare it with
Van Driest II.  The tool uses the freestream conditions for every surface, whatever its angle to the flow.

The other choices are for comparison, or for matching an estimate made with them.  Without heat transfer all of them are
within 10% of each set of measurements on average up to Mach 3.6, and all but White-Christoph are 9% to 23% low at Mach
4.5.  Winter-Gaudet, Frankl-Voishel, Hoerner, Hoerner Subsonic, Raymer and General Dynamics Hypersonic are factors for
an adiabatic wall.

The correction lowers turbulent friction by about 2% at Mach 0.5, 5% at Mach 0.8 and 20% at Mach 2.  The choices agree
within about 8% up to Mach 2.  By Mach 7 they range from 25% to 33% of the low-speed friction, so try more than one at
hypersonic speed.

None is the default, and gives low-speed friction at every Mach number.  That is more than the friction measured at
high speed (Figure 9), so change Compressibility before using the tool at supersonic speed.  Keep the same choice when
comparing designs.

Leave Wall T off unless the skin temperature is known.  A lower wall temperature gives more friction, and a higher one
less (Figure 7).

### Form factor

Use an equation that was made for the kind of part.  EDET Advanced is for supercritical airfoils; the Schemensky
equations are for 6 series and 4 digit airfoils; the Jenkinson nacelle factors are for a nacelle on a wing or on the
aft fuselage.  Shevell, Kroo and DATCOM include sweep and Mach number.

Most of the body equations rise steeply as $l/d$ gets small (Figure 13).  Check the FF column for any short body.  A
part inside the airplane, such as the Seat [Custom](Custom.md) component, can show a very large FF, but it adds no
drag: CompGeom trims away all of its area as long as the component around it is in the set too.

### Laminar flow

According to Raymer [18], most airplanes have 10% to 20% laminar flow over the wing and tail, and almost none over the
fuselage.  The Piaggio GP180 can have up to 50% on the wing and tail and 20% to 35% on the fuselage.

### Interference factor

$Q$ is 1 for a part with no interference, and larger for one close to another, such as a nacelle under a wing.  Take
it from a drag buildup reference such as Raymer [18].  Jenkinson Tail sets $Q$ to 1.2, which is part of that method.

## Skin Friction Equations

The friction coefficient here is always the average over the plate, not the local value at a point.  References
name the two differently, and some swap the symbols.

| Reference                   | Local         | Average  |
|:----------------------------|:--------------|:---------|
| This page                   |               | $C_f$    |
| White [3]                   | $C_f$         | $C_D$    |
| Hoerner [1]                 | $C_\tau$      | $C_f$    |
| Schlichting [6]             | $c_f'$        | $c_f$    |
| Anderson [5]                | $c_f$         | $C_f$    |
| White and Christoph [2]     | $C_f$         | $C_D$    |

In the equations, $\log$ is the logarithm to base 10 and $\ln$ is the natural logarithm.

### Laminar

Blasius [19]:

$$
C_f = \frac{1.32824}{\sqrt{Re}}
$$

### Smooth turbulent

These equations are for low speed.  None of them has a Mach number.

| Turb. Cf Eqn                              | Equation                                                    | Reference |
|:------------------------------------------|:------------------------------------------------------------|:----------|
| Explicit Fit of Spalding                  | $C_f = 0.523\,/\,\ln^2(0.06\,Re)$                           | [3]       |
| Explicit Fit of Spalding-Chi              | $C_f = 0.430\,/\,(\log Re)^{2.56}$                          | [2]       |
| Explicit Fit of Schoenherr                | $C_f = (3.46\,\log Re - 5.6)^{-2}$                          | [1]       |
| Implicit Schoenherr                       | $\sqrt{C_f}\,\log(Re\,C_f) = 0.242$                         | [1]       |
| Implicit Karman-Schoenherr                | $4.13\,\sqrt{C_f}\,\log(Re\,C_f) = 1$                       | [3]       |
| Power Law Blasius                         | $C_f = 0.072\,/\,Re^{1/5}$                                  | [6]       |
| Power Law Prandtl Low Re                  | $C_f = 0.074\,/\,Re^{1/5}$                                  | [1]       |
| Power Law Prandtl Medium Re               | $C_f = 0.0315\,/\,Re^{1/7}$                                 | [3]       |
| Power Law Prandtl High Re                 | $C_f = 0.0725\,/\,Re^{1/5}$                                 | [3]       |
| Schlichting                               | $C_f = 0.455\,/\,(\log Re)^{2.58}$                          | [6]       |
| Schultz-Grunow Estimate of Schoenherr     | $C_f = 0.427\,/\,(\log Re - 0.407)^{2.64}$                  | [1]       |

![Figure 3. Turbulent friction equations](images/ParasiteDrag_turbulent.png "Figure 3. Turbulent friction equations")

*Figure 3. Friction coefficient of each smooth turbulent equation.*

![Figure 4. Difference between the equations](images/ParasiteDrag_difference.png "Figure 4. Difference between the equations")

*Figure 4. The same equations, as their difference from Implicit Karman-Schoenherr.*

### Rough turbulent

Hoerner [1] describes the effect of roughness this way.  A turbulent boundary layer has a thin laminar sublayer next to
the surface.  A surface whose grains are submerged in the sublayer has the friction of a smooth one.  The sublayer gets
thinner as the Reynolds number rises, and above a certain Reynolds number the grains begin to emerge from it.  The
friction coefficient then becomes constant.

The roughness height, $k$, is the grain size of the sand that gives the same drag as the surface.  To use it, set Turb.
Cf Eqn to Roughness Schlichting Avg, and enter $k$ for each component in the Rough. Ht. column, in the model length
unit.  Hoerner gives these approximate grain sizes:

| Surface                              | Micrometers | Inches  |
|:-------------------------------------|------------:|--------:|
| Finished and polished surface        | 0.5         | 0.00002 |
| Aircraft-type sheet metal            | 2           | 0.0001  |
| Optimum sprayed paint                | 5           | 0.0002  |
| Paint in aircraft mass production    | 20          | 0.001   |
| Incorrectly sprayed aircraft paint   | 200         | 0.008   |

Schlichting's equation [6] for the friction of a fully rough surface is

$$
C_f = \left( 1.89 + 1.62\,\log\frac{L}{k} \right)^{-2.5}
$$

where $L$ is $L_{ref}$, or the length of the laminar run when that part of the friction is taken out.  The program
computes both this and the smooth Schlichting equation, and uses the larger.  A small enough height, or zero, therefore
gives the smooth friction.

For example, take a wing with a chord of 4 m at a Reynolds number of 20 million.  With the heights above, the sheet
metal and the optimum paint give the smooth friction, 0.0027.  The mass production paint gives 4% more, and the
incorrectly sprayed paint 59% more.

The top of Figure 5 shows this at low speed.  Each line follows the smooth one up to some Reynolds number, and is level
from there on.  The bottom shows Mach 2, where there are two ways to account for the Mach number:

- Roughness Schlichting Avg, with Compressibility set to Hoerner.  This is the one to use.
- Roughness Schlichting Avg Compressible [7], which has a factor for Mach number built in.

The second is

$$
C_f = \frac{C_{f,rough}}{\left( 1 + \frac{\gamma - 1}{2}\,M^2 \right)^{0.467}}
$$

where $C_{f,rough}$ is the friction from Roughness Schlichting Avg, $M$ the Mach number and $\gamma$ the ratio of
specific heats.  Compressibility shows None and is grayed with this equation, so the friction is not corrected twice.
Its friction is higher than that measured on rough surfaces, as [Rough surfaces at high
speed](#rough-surfaces-at-high-speed) shows.

![Figure 5. Roughness](images/ParasiteDrag_roughness.png "Figure 5. Roughness")

*Figure 5. Friction coefficient for four roughness heights: at low speed from Roughness Schlichting Avg (top), and at
Mach 2 from Roughness Schlichting Avg with Hoerner and from Roughness Schlichting Avg Compressible (bottom).*

## Compressibility Corrections

The measured friction coefficient falls as the Mach number rises (Figures 9 to 11).  Each correction finds it from the
low-speed equation chosen, evaluated at a changed Reynolds number, which is taken to be at least 1000:

$$
C_f(Re, M) = \frac{1}{F_c}\,C_{f,i}\left( F_{Rx}\,Re \right)
$$

where $C_{f,i}$ is the low-speed equation, and $F_c$ and $F_{Rx}$ depend on the Mach number, the air temperature and the
wall temperature.  Every turbulent equation can be corrected, except Roughness Schlichting Avg Compressible, which has
its own factor.  Figure 6 compares the corrections.

![Figure 6. Compressibility corrections](images/ParasiteDrag_compressibility.png "Figure 6. Compressibility corrections")

*Figure 6. Friction coefficient with each correction as a fraction of its low-speed value, at a Reynolds number of 10
million, for an adiabatic wall in air at 216.65 K.  The turbulent equation is Schlichting.  Those from Winter-Gaudet to
General Dynamics Hypersonic in the legend are only for an adiabatic wall.  Hoerner Subsonic ends at Mach 1.  Eckert h\*
lies on Eckert T\* up to about Mach 4.  Laminar is the [laminar friction](#laminar-flow-at-high-speed) of every
correction but Eckert h\* and Hoerner's.*

### Wall temperature

An adiabatic wall is one with no heat transfer.  Its temperature is $T_{aw}$.  With $T_e$ the air temperature,

$$
\frac{T_{aw}}{T_e} = 1 + r\,\frac{\gamma - 1}{2}\,M^2
$$

where $r$ is the recovery factor.  The wall temperature $T_w$ is $T_{aw}$ unless Wall T is turned on.  Then it is the
temperature entered, for Van Driest II, White-Christoph, Spalding-Chi, Sommer-Short T', Eckert T* and Eckert h*, and for
the laminar friction that goes with them.  With these a hot or cold wall changes the friction at any speed, even Mach 0
(Figure 7).  The other corrections are for an adiabatic wall, and Wall T is grayed with them and with None.

![Figure 7. Wall temperature](images/ParasiteDrag_wall.png "Figure 7. Wall temperature")

*Figure 7. Friction coefficient from Van Driest II as a fraction of its low-speed value, at a Reynolds number of
10 million and 216.65 K.  The circles are at the adiabatic wall temperature.*

Re/L + Mach Control has no air temperature, so 216.65 K, that of the lower stratosphere, is used.  With an adiabatic
wall, another flight temperature changes the friction by less than 1% at Mach 2.  With a wall temperature entered, it is
the ratio $T_w/T_e$ that matters, so enter the wall temperature that gives the right ratio to 216.65 K.

Below, $\mu(T)$ is the viscosity of air at temperature $T$, given under [Viscosity](#viscosity).

### Van Driest II

Van Driest's second method [20], as given by Hopkins [21], with $r = 0.88$:

$$
F_c = \frac{T_{aw}/T_e - 1}{\left( \arcsin\frac{2A^2 - B}{\sqrt{4A^2 + B^2}} +
  \arcsin\frac{B}{\sqrt{4A^2 + B^2}} \right)^2}
\qquad
F_{Rx} = \frac{1}{F_c}\,\frac{\mu(T_e)}{\mu(T_w)}
$$

where

$$
A^2 = \frac{T_{aw} - T_e}{T_w}
\qquad
B = \frac{T_{aw}}{T_w} - 1
$$

### White-Christoph

White and Christoph [2] fit their own analysis of the boundary layer, with $r = 0.89$:

$$
F_c = \frac{1}{f^2}\,\frac{T_w}{T_e}
\qquad
F_{Rx} = f\,\frac{T_e}{T_w}\,\frac{\mu(T_e)}{\mu(T_w)}
\qquad
f = \frac{1 + 0.22\,r\,\frac{\gamma - 1}{2}\,M^2\,\frac{T_e}{T_w}}{1 + 0.3\left( \frac{T_{aw}}{T_w} - 1 \right)}
$$

### Spalding-Chi

Spalding and Chi [25] use Van Driest's $F_c$, and fitted $F_{Rx}$ to measurements.  As given by Cary and Bertram [34],
with $r = 0.89$:

$$
F_{Rx} = \frac{1}{F_c}\left( \frac{T_{aw}}{T_e} \right)^{0.772}\left( \frac{T_w}{T_e} \right)^{-1.474}
$$

It is separate from the Explicit Fit of Spalding-Chi, which is a low-speed equation.  Either can be used without the
other.

### Sommer-Short T'

Sommer and Short [22] evaluate the low-speed equation with the air's properties at a reference temperature $T'$ between
those of the air and the wall, with $r = 0.89$:

$$
\frac{T'}{T_e} = 1 + 0.035\,M^2 + 0.45\left( \frac{T_w}{T_e} - 1 \right)
\qquad
F_c = \frac{T'}{T_e}
\qquad
F_{Rx} = \frac{T_e}{T'}\,\frac{\mu(T_e)}{\mu(T')}
$$

The 0.035 was found with $\gamma = 1.4$, and does not follow Gamma.

### Eckert T*

Eckert's reference temperature method in White and Christoph's summary [2], with $r = 0.89$:

$$
\frac{T^*}{T_e} = 0.5 + 0.039\,M^2 + 0.5\,\frac{T_w}{T_e}
\qquad
F_c = \frac{T^*}{T_e}
\qquad
F_{Rx} = \frac{T_e}{T^*}\,\frac{\mu(T_e)}{\mu(T^*)}
$$

The 0.039 is for $\gamma = 1.4$, and does not follow Gamma.

### Eckert h*

The same method with enthalpies in place of temperatures, and air that is not a perfect gas.  With $h_e$ and $h_w$ the
enthalpies of the air at $T_e$ and $T_w$, $u$ its speed and $r = 0.89$, the reference enthalpy is

$$
h^* = \frac{h_e + h_w}{2} + 0.22\,r\,\frac{u^2}{2}
\qquad
F_c = \frac{\rho_e}{\rho^*}
\qquad
F_{Rx} = \frac{\rho^*}{\rho_e}\,\frac{\mu_e}{\mu^*}
$$

where $\rho^*$ and $\mu^*$ are the density and viscosity of air with that enthalpy, at the pressure of the freestream.
An adiabatic wall has the enthalpy $h_e + r\,u^2/2$, and is cooler than a perfect gas would make it: about 2800 K in
place of 4100 K at Mach 10.

The air is a mixture of N2, O2, NO, N and O in chemical equilibrium.  Above 1000 K its viscosity comes from the values
Gupta and others [27] give for each gas.  Its enthalpy, density and viscosity agree with the tables of Thompson and
others [28] within about 10% up to 6000 K.  Ions are left out.  Gamma has no effect but to set the speed from the Mach
number.

Up to Mach 4 this is within 2% of Eckert T*.  At Mach 10 it gives about 17% more friction on an adiabatic wall, and 3%
more on a wall at 300 K.  Re/L + Mach Control has no pressure, so that of 20 km in the standard atmosphere, 5475 Pa, is
used.  Any pressure from 100 to 22,600 Pa gives the same friction within 0.5% up to Mach 8, and 7% up to Mach 20.

![Figure 8. Eckert h* and T*](images/ParasiteDrag_enthalpy.png "Figure 8. Eckert h* and T*")

*Figure 8. Friction coefficient from the two Eckert methods as a fraction of its low-speed value, at a Reynolds number
of 10 million, 216.65 K and 5475 Pa.  The dashed lines are for a wall at 300 K.*

### Winter-Gaudet

Winter and Gaudet [26] fitted both factors to the friction and velocity they measured on the wall of a wind tunnel from
Mach 0.2 to 2.8, with no heat transfer:

$$
F_c = \left( 1 + 0.2\,M^2 \right)^{1/2}
\qquad
F_{Rx} = \frac{1 + 0.056\,M^2}{F_c}
$$

They expected the method to hold below about Mach 5.

### Frankl-Voishel

A factor on the friction alone, fitted by Rubesin, Maydew and Varga [23] to an extension of the analysis of Frankl and
Voishel:

$$
F_c = \left( 1 + \frac{\gamma - 1}{2}\,M^2 \right)^{0.467}
\qquad
F_{Rx} = 1
$$

This is the factor in Roughness Schlichting Avg Compressible.

### Hoerner

Hoerner [1] fitted a factor for smooth turbulent friction to measurements up to about Mach 9 without heat transfer.  For
rough surfaces he suggests doubling the exponent:

$$
F_c = \left( 1 + 0.15\,M^2 \right)^{0.58}
\qquad
F_{c,rough} = \left( 1 + 0.15\,M^2 \right)^{1.16}
\qquad
F_{Rx} = 1
$$

### Hoerner Subsonic

Hoerner's interpolations for subsonic speed [1]:

$$
\frac{1}{F_c} = 1 - 0.09\,M^2
\qquad
\frac{1}{F_{c,rough}} = 1 - 0.12\,M^2
\qquad
F_{Rx} = 1
$$

They are for speeds up to Mach 1.  Above it they are an error, and the components have no drag.

### Raymer

The factor in Raymer's friction equation [18], where it multiplies the Schlichting equation:

$$
F_c = \left( 1 + 0.144\,M^2 \right)^{0.65}
\qquad
F_{Rx} = 1
$$

### General Dynamics Hypersonic

The factor the General Dynamics *Aerospace Handbook* [24] gives for hypersonic speed, derived from Eckert's method with
the Schlichting equation:

$$
F_c = \left( 1 + 0.1296\,M^2 \right)^{0.648}
\qquad
F_{Rx} = 1
$$

### Comparison with measurements

Figures 9 and 10 compare the corrections, drawn as lines, with measurements on smooth surfaces, drawn as symbols.  The
turbulent equation is Implicit Karman-Schoenherr, and the lines are in air as cold as that of a tunnel whose reservoir
is at 300 K.  Measurements on rough surfaces are under [Rough surfaces at high speed](#rough-surfaces-at-high-speed).

Figure 9 is average friction, which is what the tool computes.  Chapman and Kester [29] measured it on cylinders with a
force balance, at Reynolds numbers of 6 to 16 million.  Their points at Mach 0.51 and 0.81 set the low-speed friction
the others are divided by, so are little test of a correction.  Coles [30] found it from the boundary layer on a flat
plate, at 3 to 10 million.

![Figure 9. Measured average friction](images/ParasiteDrag_measured.png "Figure 9. Measured average friction")

*Figure 9. Average friction coefficient as a fraction of its low-speed value, measured (symbols) and from each
correction at a Reynolds number of 10 million (lines), on a smooth adiabatic wall.  Eckert h\* lies on Eckert T\*.*

Figure 10 is the local friction at one place, which a small balance in the surface measures directly.  The tool's local
friction is the slope of its average friction times the Reynolds number.  Measured and computed friction are compared
at the same Reynolds number of momentum thickness.  Winter and Gaudet [26] measured the wall of a tunnel, at Reynolds
numbers far higher than the others: 12,000 to 210,000 in place of 1600 to 10,000 for Hakkinen [31] and Coles [30].  The
tool's low-speed friction is within 2% of theirs at Mach 0.2.

![Figure 10. Measured local friction](images/ParasiteDrag_measured_local.png "Figure 10. Measured local friction")

*Figure 10. Local friction coefficient as a fraction of its low-speed value, measured (symbols) and from each correction
at a momentum thickness Reynolds number of 10,000 (lines), on a smooth adiabatic wall.  Eckert h\* lies on Eckert T\*.*

This table gives how far the friction from each correction is above or below each set of measurements, on average, at
the Mach and Reynolds numbers of each measurement.  The columns for Coles have both his average and his local friction.

| Correction                  | Winter and Gaudet, Mach 0.4 to 0.8 | Winter and Gaudet, Mach 1.4 to 2.8 | Hakkinen, Mach 1.5 to 1.75 | Chapman and Kester, Mach 2 to 3.6 | Coles, Mach 2.6 | Coles, Mach 3.7 | Coles, Mach 4.5 |
|:----------------------------|:-----------------------------------|:-----------------------------------|:---------------------------|:----------------------------------|:----------------|:----------------|:----------------|
| Van Driest II               | 0%                                 | 2%                                 | -3%                        | 7%                                | 4%              | 0%              | 0%              |
| White-Christoph             | 1%                                 | 4%                                 | 0%                         | 7%                                | 5%              | -2%             | -5%             |
| Spalding-Chi                | 0%                                 | 1%                                 | -4%                        | 4%                                | 1%              | -6%             | -9%             |
| Sommer-Short T'             | 0%                                 | -1%                                | -5%                        | 1%                                | -1%             | -10%            | -13%            |
| Eckert T*                   | 0%                                 | -4%                                | -7%                        | -3%                               | -5%             | -14%            | -18%            |
| Eckert h*                   | 0%                                 | -4%                                | -7%                        | -3%                               | -5%             | -14%            | -18%            |
| Winter-Gaudet               | 0%                                 | -1%                                | -7%                        | -1%                               | -3%             | -12%            | -15%            |
| Frankl-Voishel              | 0%                                 | 0%                                 | -7%                        | 0%                                | -2%             | -9%             | -11%            |
| Hoerner                     | 0%                                 | 0%                                 | -7%                        | -1%                               | -3%             | -12%            | -16%            |
| Hoerner Subsonic            | 0%                                 | -                                  | -                          | -                                 | -               | -               | -               |
| Raymer                      | 0%                                 | -3%                                | -9%                        | -5%                               | -7%             | -18%            | -23%            |
| General Dynamics Hypersonic | 0%                                 | 0%                                 | -7%                        | -1%                               | -3%             | -14%            | -18%            |

Winter-Gaudet was fitted to Winter and Gaudet's measurements, so its agreement with them is no test of it.  Hakkinen
thought his friction at Mach 1.75 might be high, from transition close ahead of the balance.  Chapman and Kester put
the uncertainty of their friction force at 2% to 4%, and that of the low-speed friction of a flat plate, which matters
most to Coles' ratios, at about 5%.  At Mach 4, Van Driest II gives about 6% less friction in flight than in a cold
tunnel at the same Mach and Reynolds numbers.

Only the first six corrections take a wall temperature.  This table compares them with friction on walls far colder than
adiabatic.  Sommer and Short [22] measured the average friction of models fired from a gun.  Hopkins and others [32]
give local friction on plates and on the wall of a tunnel, at 0.3 to 0.5 of the adiabatic wall temperature.

| Correction      | Sommer and Short, Mach 2.8 to 3.8 | Sommer and Short, Mach 5.6 to 7 | Hopkins, plates, Mach 6.5 to 7.4 | Hopkins, tunnel wall, Mach 7.4 |
|:----------------|:----------------------------------|:--------------------------------|:---------------------------------|:-------------------------------|
| Van Driest II   | 3%                                | 12%                             | -2%                              | -7%                            |
| White-Christoph | 7%                                | 27%                             | -4%                              | -10%                           |
| Spalding-Chi    | -11%                              | -11%                            | -21%                             | -23%                           |
| Sommer-Short T' | 2%                                | 8%                              | -12%                             | -18%                           |
| Eckert T*       | 0%                                | 3%                              | -18%                             | -24%                           |
| Eckert h*       | 0%                                | 3%                              | -18%                             | -24%                           |

Sommer-Short T' was fitted to Sommer and Short's measurements.  The measurements on cold walls disagree with each other
more than those without heat transfer do: near Mach 7 every correction is lower against Hopkins' than against Sommer and
Short's, by 10 to 37 points.

### Laminar flow at high speed

With any choice but None and Hoerner's, the laminar friction is corrected as well, by evaluating the Blasius equation
with the air's properties at the reference temperature $T^*$ given under [Eckert T*](#eckert-t) [3], with $r =
\sqrt{0.72}$:

$$
C_f = \frac{1.32824}{\sqrt{Re}}\,\sqrt{\frac{T_e}{T^*}\,\frac{\mu(T^*)}{\mu(T_e)}}
$$

With Eckert h* the density and viscosity ratios are those at the reference enthalpy, with the same $r$.  Hoerner [1]
divides the Blasius equation by $(1 + 0.045\,M^2)^{1/4}$, up to about Mach 5.  Hoerner Subsonic leaves it unchanged.

### Rough surfaces at high speed

The measured friction of a rough surface falls faster with Mach number than that of a smooth one.  At Mach 2 it was
about 57% of its low-speed value on Goddard's cylinders covered in sandpaper [33], and 76% on the smooth cylinders of
Chapman and Kester [29].  It was 29% to 31% on the rough ones at Mach 3.7, and 55% on the smooth ones at Mach 3.6.

Hoerner and Hoerner Subsonic have a separate factor for rough friction, $F_{c,rough}$.  With Roughness Schlichting Avg
the program divides the rough friction by $F_{c,rough}$ and the smooth friction by $F_c$, and uses the larger.  The
other corrections have no such factor, and the program divides the rough friction by their $F_c$.

Figure 11 compares the methods with Goddard's measurements.  Above Mach 1, Roughness Schlichting Avg with Hoerner is
within about 11% of them.  Roughness Schlichting Avg Compressible, whose factor is that of
[Frankl-Voishel](#frankl-voishel), is 33% to 112% above them.  Roughness Schlichting Avg with any of the remaining
corrections is at least 14% above them.

![Figure 11. Measured rough friction](images/ParasiteDrag_measured_rough.png "Figure 11. Measured rough friction")

*Figure 11. Average friction coefficient of a fully rough surface as a fraction of its low-speed value, measured
(symbols), from Roughness Schlichting Avg with Hoerner and with Hoerner Subsonic, and from Roughness Schlichting Avg
Compressible (lines), for $L_{ref}/k = 500$ on an adiabatic wall at a Reynolds number of 8 million.  Hoerner Subsonic
ends at Mach 1.*

## Form Factor Equations

The form factor multiplies the friction of a flat plate to give the drag of a shape with thickness.  For a
wing section, Hoerner [1] attributes the increase to a higher average velocity and to pressure drag.  Manual uses the
value entered in the FF column.

### Wings

In these equations $t$ stands for the thickness ratio $t/c$, $\Lambda_{c/4}$ and $\Lambda_{c/2}$ for the sweep of the
quarter chord and half chord lines averaged over the
wing by area, and $M$ for the Mach number.  Figure 12 compares the equations.

| FF Equation           | Form factor                                                                       | Reference |
|:----------------------|:----------------------------------------------------------------------------------|:----------|
| EDET Conventional     | $1 + 2.94206\,t + 7.16974\,t^2 + 48.8876\,t^3 - 1403.02\,t^4 + 8598.76\,t^5 - 15834.3\,t^6$ | [10] |
| EDET Advanced         | $1 + 4.275\,t$                                                                    | [10]      |
| Hoerner (default)     | $1 + 2\,t + 60\,t^4$                                                              | [1]       |
| Covert                | $1 + 1.8\,t + 50\,t^4$                                                            | [4]       |
| Shevell               | $1 + Z\,t + 100\,t^4$                                                             | [12], [15] |
| Kroo                  | See below                                                                         | [13]      |
| Torenbeek             | $1 + 2.7\,t + 100\,t^4$                                                           | [14]      |
| DATCOM                | $\left( 1 + L\,t + 100\,t^4 \right) R_{LS}$                                       | [11]      |
| Schemensky 6 Series AF | $1 + 1.44\,t + 2\,t^2$                                                           | [9]       |
| Schemensky 4 Series AF | $1 + 1.68\,t + 3\,t^2$                                                           | [9]       |
| Jenkinson Wing        | $1 + \left( 3.3\,t - 0.008\,t^2 + 27\,t^3 \right) \cos^2\Lambda_{c/2}$            | [8]       |
| Jenkinson Tail        | $1 + 3.52\,t\,\cos^2\Lambda_{c/2}$, with $Q = 1.2$                                | [8]       |

![Figure 12. Wing form factors](images/ParasiteDrag_wing_ff.png "Figure 12. Wing form factors")

*Figure 12. Wing form factor equations at Mach 0.8 with 30 degrees of sweep, for an airfoil thickest ahead of 30%
chord.*

In the Shevell equation,

$$
Z = \frac{\left( 2 - M^2 \right)\cos\Lambda_{c/4}}{\sqrt{1 - M^2\cos^2\Lambda_{c/4}}}
$$

It has no value once $M\cos\Lambda_{c/4}$ reaches 1.  The table then shows N/A for the component's FF, f, CD and
% Total, and the component adds nothing to the total drag.  A script also gets an error, and values of FF and f that are
not numbers.

Kroo's equation is

$$
FF = 1 + \frac{2.2\,\cos^2\Lambda_{c/4}}{\sqrt{1 - M^2\cos^2\Lambda_{c/4}}}\,t +
  \frac{1.21\,\cos^2\Lambda_{c/4}\left( 1 + 5\cos^2\Lambda_{c/4} \right)}{2\left( 1 - M^2\cos^2\Lambda_{c/4} \right)}\,t^2
$$

and is 1 once $M\cos\Lambda_{c/4}$ reaches 1.

In the DATCOM equation, $L$ depends on where the airfoil is thickest: 2.0 if that is ahead of 30% chord, 1.2 if it is
at 30% or aft.  A NACA 4 digit airfoil is thickest just ahead of 30%, so it has 2.0.  The lifting surface factor
$R_{LS}$ is a fit to the DATCOM's chart.  With $c = \cos\Lambda_{c/4}$ it is

$$
R_{LS} = a_3\,c^3 + a_2\,c^2 + a_1\,c + a_0
$$

with these coefficients.  Between the Mach numbers listed $R_{LS}$ is interpolated linearly, and beyond them it stays
at the nearest one.

| Mach number  | $a_3$   | $a_2$  | $a_1$   | $a_0$  |
|:-------------|--------:|-------:|--------:|-------:|
| 0.25         | -2.0292 | 3.6345 | -1.3910 | 0.8521 |
| 0.60         | -1.9735 | 3.4504 | -1.1860 | 0.8580 |
| 0.80         | -1.6538 | 2.8650 | -0.8860 | 0.9340 |
| 0.90         | -1.8316 | 3.3944 | -1.3596 | 1.1567 |

The DATCOM method takes the friction coefficient at the flight Mach number, so use it with a compressibility correction.

### Bodies

In these equations $R$ stands for the fineness ratio $l/d$, and $M$ for the Mach number.  Figure 13 compares them.

| FF Equation                       | Form factor                                                        | Reference |
|:----------------------------------|:-------------------------------------------------------------------|:----------|
| Schemensky DATCOM RAND Fuselage   | $1 + 60\,R^{-3} + 0.0025\,R$                                       | [9]       |
| Schemensky DATCOM RAND Nacelle    | $1 + 0.35\,R^{-1}$                                                 | [9]       |
| Hoerner Streamlined Body (default) | $1 + 1.5\,R^{-1.5} + 7\,R^{-3}$                                   | [1]       |
| Torenbeek                         | $1 + 2.2\,R^{-1.5} + 3.8\,R^{-3}$                                  | [14]      |
| Shevell                           | $1 + 2.8\,R^{-1.5} + 3.8\,R^{-3}$                                  | [15]      |
| Covert                            | $1.02\left( 1 + 1.5\,R^{-1.5} + 7\,R^{-3} \left( 1 - M^3 \right)^{-0.6} \right)$ | [4] |
| Jenkinson Fuselage                | $1 + 2.2\,R^{-1.5} - 0.9\,R^{-3}$                                  | [8]       |
| Jenkinson Wing Mounted Nacelle    | 1.25                                                               | [8]       |
| Jenkinson Aft Fuse Mounted Nacelle | 1.5                                                               | [8]       |

![Figure 13. Body form factors](images/ParasiteDrag_body_ff.png "Figure 13. Body form factors")

*Figure 13. Body form factor equations at Mach 0.*

Covert's equation has no value at Mach 1 and above.  As with Shevell's wing equation, the table then shows N/A and the
component adds nothing to the total drag.

## Atmosphere Models

US Standard Atmosphere 1976 [16] covers altitudes up to 84,852 m, and holds its values constant above that.  USAF 1966
[17] is a simpler model with a constant temperature above the tropopause, and covers altitudes up to 82,021 ft; above
that its values stay constant.  The two agree up to about 65,000 ft (Figure 14).  Use US Standard Atmosphere 1976 unless
you are matching data reduced with the other.

![Figure 14. Atmosphere models](images/ParasiteDrag_atmosphere.png "Figure 14. Atmosphere models")

*Figure 14. Temperature of the two atmosphere models.*

### Viscosity

The dynamic viscosity of air at temperature $T$ follows Sutherland's law [16]:

$$
\mu(T) = \frac{\beta\,T^{3/2}}{T + S}
$$

with $\beta = 1.458 \times 10^{-6}\ \mathrm{kg/(s\,m\,K^{1/2})}$ and $S = 110.4\ \mathrm{K}$.

## Scripting

The tool runs as the analysis "ParasiteDrag".  Its inputs default to the screen's settings.

| Input                  | Meaning                                                                             |
|:-----------------------|:------------------------------------------------------------------------------------|
| GeomSet                | Geometry Set to analyze                                                             |
| UseModeFlag, ModeID    | Analyze a Mode instead of a set, and the Mode                                       |
| LengthUnit             | Model length unit, a LEN_UNITS value                                                |
| LamCfEqnChoice         | Laminar equation, a CF_LAM_EQN value                                                |
| TurbCfEqnChoice        | Turbulent equation, a CF_TURB_EQN value                                             |
| CfCompChoice           | Compressibility correction, a CF_COMPRESSIBILITY value                              |
| RefFlag                | MANUAL_REF or COMPONENT_REF                                                         |
| Sref, WingID           | Reference area, and the ID of the reference wing                                    |
| FreestreamPropChoice   | Atmosphere, an ATMOS_TYPE value                                                     |
| Vinf, VelocityUnit     | Speed and its unit, a VEL_UNITS value                                               |
| Altitude, AltLengthUnit | Altitude and its unit, PD_UNITS_IMPERIAL or PD_UNITS_METRIC                        |
| DeltaTemp, Temperature, TempUnit | Temperature offset, temperature, and their unit, a TEMP_UNITS value       |
| WallTempFlag, WallTemp | Whether the wall has a temperature of its own, and that temperature, in TempUnit    |
| Pressure, PresUnit     | Pressure and its unit, a PRES_UNITS value                                           |
| Density                | Density, in slug/ft^3 or kg/m^3 as AltLengthUnit is imperial or metric              |
| SpecificHeatRatio      | Ratio of specific heats                                                             |
| DynaVisc, KineVisc     | No effect; the viscosity is computed from the temperature                           |
| Re_L, Mach             | Reynolds number per unit length, and Mach number                                    |
| RecomputeGeom          | Recompute the geometry; turn it off to change only the flow or the equations        |
| ExportSubCompFlag      | Rows for every surface and sub-surface, as Export Sub-Components                    |
| FileName               | Name of the csv file; empty, the default, for the one named for the model           |

Every run writes the table to a file.  Without a FileName it is named for the model, such as
`model_ParasiteBuildUp.csv`, or has the name set by SetComputationFileName with DRAG_BUILD_CSV_TYPE.

CF_TURB_SCHLICHTING_COMPRESSIBLE is the Schlichting equation.  The word COMPRESSIBLE in its name is misleading: it has
no Mach number, and is corrected with CfCompChoice like the others.

A component's inputs are Parms in its ParasiteDragProps group.

| Parm                       | Meaning                                                                       |
|:---------------------------|:------------------------------------------------------------------------------|
| FFBodyEqnType, FFWingEqnType | Form factor equation, an FF_B_EQN or FF_W_EQN value                         |
| FFUser                     | Form factor when the equation is Manual                                       |
| PercLam                    | Percent laminar                                                               |
| Q                          | Interference factor                                                           |
| Roughness                  | Roughness height                                                              |
| IncorporatedGen            | Group, as the number of generations up to the ancestor; 0 is SELF             |

SetGeomIncorporatedAncestorID sets the group from the ancestor's ID.  A sub-surface has the same Parms in a group of
the same name, except IncorporatedGen, and its treatment is the IncludeFlag Parm in its SubSurface group.
AddExcrescence, DeleteExcrescence and DeleteAllExcrescences edit the excrescences, and SetParasiteDragRefWingID sets
the reference wing.

The results are a "Parasite_Drag" Result.

| Result                                  | Contents                                                         |
|:----------------------------------------|:-----------------------------------------------------------------|
| Num_Comp, Comp_ID, Comp_Label           | Number of components, their IDs and labels                       |
| Comp_SurfNum                            | Number of the surface a row is for                               |
| Comp_Swet, Comp_Lref, Comp_Re           | Wetted area, reference length and Reynolds number                |
| Comp_PercLam, Comp_Cf, Comp_Roughness   | Percent laminar, friction coefficient and roughness height       |
| Comp_FineRat                            | Thickness ratio or fineness ratio                                |
| Comp_FFEqn, Comp_FFEqnName              | Form factor equation and its name                                |
| Comp_FFOut, Comp_FFIn                   | Form factor of the equation, and the one entered, used instead when the equation is Manual |
| Comp_Q, Comp_f, Comp_CD, Comp_PercTotalCD | Interference factor, drag area, drag coefficient and fraction of the total, 0 to 1  |
| Num_Excres, Excres_Label, Excres_Type, Excres_Input | Number of excrescences, and each one's name, type and value |
| Excres_f, Excres_Amount, Excres_PercTotalCD | Drag area, drag coefficient and fraction of the total, 0 to 1            |
| Geom_f_Total, Geom_CD_Total, Geom_Perc_Total | Totals of the components                                    |
| Excres_f_Total, Excres_CD_Total, Excres_Perc_Total | Totals of the excrescences                            |
| Total_f_Total, Total_CD_Total, Total_Perc_Total | Total drag area, drag coefficient and fraction, 1        |
| LamCfEqnName, TurbCfEqnName, CfCompName | Names of the friction equations and the correction applied       |
| FC_WallTemp                             | Wall temperature entered; the adiabatic one if none is, or if the correction takes none |
| FC_Mach, FC_Alt, FC_Vinf, FC_Temp, FC_Pres, FC_Rho, FC_dTemp, FC_Sref, Re_L | Flow condition and reference area |
| Alt_Label, Vinf_Label, Temp_Label, Pres_Label, Rho_Label, Sref_Label, Swet_Label, Lref_Label, f_Label | Quantity names with their units |

For example, this compares a wing's friction with and without the correction at Mach 0.8.

```python
import openvsp as vsp

wing_id = vsp.AddGeom( "WING" )
vsp.SetParmVal( wing_id, "PercLam", "ParasiteDragProps", 10.0 )
vsp.Update()

analysis = "ParasiteDrag"
vsp.SetAnalysisInputDefaults( analysis )
vsp.SetIntAnalysisInput( analysis, "RefFlag", [ vsp.COMPONENT_REF ] )
vsp.SetStringAnalysisInput( analysis, "WingID", [ wing_id ] )
vsp.SetIntAnalysisInput( analysis, "VelocityUnit", [ vsp.V_UNIT_MACH ] )
vsp.SetDoubleAnalysisInput( analysis, "Vinf", [ 0.8 ] )
vsp.SetDoubleAnalysisInput( analysis, "Altitude", [ 35000.0 ] )

for comp in [ vsp.CF_COMP_NONE, vsp.CF_COMP_VAN_DRIEST_II ]:
    vsp.SetIntAnalysisInput( analysis, "CfCompChoice", [ comp ] )
    rid = vsp.ExecAnalysis( analysis )
    print( vsp.GetStringResults( rid, "CfCompName" )[0], vsp.GetDoubleResults( rid, "Total_CD_Total" )[0] )
```

These functions write tables for checking the equations and atmosphere models.

| Function                   | Writes                                                                        |
|:---------------------------|:------------------------------------------------------------------------------|
| WriteCfEqnCSVFile          | Friction coefficient of every equation against Reynolds number                |
| WritePartialCfMethodCSVFile | Friction coefficient with part of the length laminar                         |
| WriteBodyFFCSVFile         | Body form factors against $d/l$                                               |
| WriteWingFFCSVFile         | Wing form factors against $t/c$, at Mach 0.8 with 30 degrees of sweep         |
| WriteAtmosphereCSVFile     | An atmosphere model against altitude                                          |

## References

1. Hoerner, S. F., *Fluid-Dynamic Drag*, Hoerner Fluid Dynamics, Brick Town, NJ, 1965.
2. White, F. M., and Christoph, G. H., "A Simple New Analysis of Compressible Turbulent Two-Dimensional Skin Friction
   Under Arbitrary Conditions," AFFDL-TR-70-133, Air Force Flight Dynamics Laboratory, 1971.
3. White, F. M., *Viscous Fluid Flow*, McGraw-Hill, New York, 2006.
4. Covert, E. E. (ed.), *Thrust and Drag: Its Prediction and Verification*, AIAA, New York, 1985.
5. Anderson, J. D., Jr., *Fundamentals of Aerodynamics*, McGraw-Hill, New York, 1991.
6. Schlichting, H., *Boundary Layer Theory*, McGraw-Hill, New York, 1987.
7. Gollos, W. W., "Boundary Layer Drag for Non-Smooth Surfaces," RM-1129, USAF Project RAND, 1953.
8. Jenkinson, L., Simpkin, P., and Rhodes, D., *Civil Jet Aircraft Design*, AIAA, Reston, VA, 1999.
9. Schemensky, R. T., "Development of an Empirically Based Computer Program to Predict the Aerodynamic Characteristics
   of Aircraft," Air Force Flight Dynamics Laboratory, 1973.
10. Feagin, R. C., et al., "Delta Method, An Empirical Drag Buildup Technique," NASA CR-151971, 1978.
11. McDonnell Douglas Astronautics Company, *The USAF Stability and Control Digital DATCOM*, St. Louis, 1979.
12. Williams, M. H., AAE 251 class notes, Purdue University,
    [archived copy](https://web.archive.org/web/20100623104005/http://aae.www.ecn.purdue.edu/~aae251/Lectures_Fall02/class13.pdf).
13. Kroo, I., AA241 class notes, Stanford University.
14. Torenbeek, E., *Synthesis of Subsonic Airplane Design*, Delft University Press, 1982.
15. Shevell, R. S., *Fundamentals of Flight*, Pearson, 1988.
16. *U.S. Standard Atmosphere, 1976*, National Aeronautics and Space Administration, Washington, D.C., 1976.
17. *Flight Test Engineering Handbook*, United States Air Force, Edwards Air Force Base, 1966.
18. Raymer, D. P., *Aircraft Design: A Conceptual Approach*, AIAA Education Series, Washington, D.C., 1992.
19. White, F. M., *Fluid Mechanics*, 5th ed., McGraw-Hill, New York, 2003.
20. Van Driest, E. R., "The Problem of Aerodynamic Heating," *Aeronautical Engineering Review*, Vol. 15, No. 10, 1956,
    pp. 26-41.
21. Hopkins, E. J., "Charts for Predicting Turbulent Skin Friction From the Van Driest Method (II)," NASA TN D-6945,
    1972.
22. Sommer, S. C., and Short, B. J., "Free-Flight Measurements of Turbulent-Boundary-Layer Skin Friction in the Presence
    of Severe Aerodynamic Heating at Mach Numbers From 2.8 to 7.0," NACA TN 3391, 1955.
23. Rubesin, M. W., Maydew, R. C., and Varga, S. A., "An Analytical and Experimental Investigation of the Skin Friction
    of the Turbulent Boundary Layer on a Flat Plate at Supersonic Speeds," NACA TN 2305, 1951.
24. *Aerospace Handbook*, 2nd ed., FZA-381-II, General Dynamics, Convair Aerospace Division, 1972.
25. Spalding, D. B., and Chi, S. W., "The Drag of a Compressible Turbulent Boundary Layer on a Smooth Flat Plate With
    and Without Heat Transfer," *Journal of Fluid Mechanics*, Vol. 18, Pt. 1, 1964, pp. 117-143.
26. Winter, K. G., and Gaudet, L., "Turbulent Boundary-Layer Studies at High Reynolds Numbers at Mach Numbers Between
    0.2 and 2.8," Royal Aircraft Establishment TR 70251, 1970; also Aeronautical Research Council R&M 3712.
27. Gupta, R. N., Yos, J. M., Thompson, R. A., and Lee, K.-P., "A Review of Reaction Rates and Thermodynamic and
    Transport Properties for an 11-Species Air Model for Chemical and Thermal Nonequilibrium Calculations to 30 000 K,"
    NASA RP-1232, 1990.
28. Thompson, R. A., Lee, K.-P., and Gupta, R. N., "Computer Codes for the Evaluation of Thermodynamic and Transport
    Properties for Equilibrium Air to 30000 K," NASA TM-104107, 1991.
29. Chapman, D. R., and Kester, R. H., "Turbulent Boundary-Layer and Skin-Friction Measurements in Axial Flow Along
    Cylinders at Mach Numbers Between 0.5 and 3.6," NACA TN 3097, 1954.
30. Coles, D., "Measurements in the Boundary Layer on a Smooth Flat Plate in Supersonic Flow," Ph.D. thesis, California
    Institute of Technology, 1953.
31. Hakkinen, R. J., "Measurements of Turbulent Skin Friction on a Flat Plate at Transonic Speeds," NACA TN 3486, 1955.
32. Hopkins, E. J., Rubesin, M. W., Inouye, M., Keener, E. R., Mateer, G. C., and Polek, T. E., "Summary and Correlation
    of Skin-Friction and Heat-Transfer Data for a Hypersonic Turbulent Boundary Layer on Simple Shapes," NASA TN D-5089,
    1969.
33. Goddard, F. E., Jr., "The Effect of Uniformly Distributed Roughness on Turbulent Skin Friction Drag at Supersonic
    Speeds," Ph.D. thesis, California Institute of Technology, 1957.
34. Cary, A. M., Jr., and Bertram, M. H., "Engineering Prediction of Turbulent Skin Friction and Heat Transfer in
    High-Speed Flow," NASA TN D-7507, 1974.
