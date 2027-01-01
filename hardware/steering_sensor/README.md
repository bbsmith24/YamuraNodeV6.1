# Steering sensor gear drive

Gears a one-turn sensor down about 3:1 from the 25 mm steering column, so lock to lock stays within one sensor turn.
Module 1, 20 degree pressure angle, 6 mm wide gears. Designed on paper and in CAD; not printed or fitted yet.

**Smallest and preferred: the 12-tooth version.**

![12-tooth version](12tooth_version.png)

| | 12-tooth | One middle shaft | Two middle shafts |
|---|---|---|---|
| Teeth | 34:35, 12:36 | 34:42, 17:42 | 34:28, 17:34, 17:32 |
| Ratio | 3.09:1, turns with the wheel | 3.05:1, turns with the wheel | 3.10:1, turns against the wheel |
| Size along the column | 21.5 mm | 21.5 mm | 21.5 mm |
| Size across | 73 x 62 mm | 80 x 71 mm | 66 x 73 mm |
| Shaft centres from the column (x, y) | (34.65, 0), (26.23, 22.64) | (38.15, 0), (26.13, 27.10) | (31.15, 0), (23.19, 24.38), (1.51, 36.12) |
| Play at the wheel, as drawn | about 1.4 degrees | about 1.3 degrees | about 2.2 degrees |

![The other two versions](both_versions.png)

Print: 2 x `column_gear_half`, plus the `12tooth_*`, `1shaft_*` or `2shaft_*` gears, one of each. The assembly files are for fitting and housing design.

- **12-tooth gear:** standard profile (no profile shift), so it runs with any module 1, 20 degree gear. The tooth bases are
  undercut, as a standard cutter leaves them: 1.54 mm wide at the narrowest.
- **Column gear:** two identical halves. The collar is 40 mm across, wider than the 36 mm gear, so each half prints standing
  on the collar with no supports. Two 2-56 x 5/16" socket head screws, 16 mm from the column centre, into heat-set inserts
  (holes 3.2 mm, 4.2 mm deep: match them to your inserts). The plastic around the inserts is 1.9 mm thick.

![Column gear half](column_gear_half.png)

- **Shafts are assumed 5 mm:** middle gears have 5.2 mm holes (free to turn), sensor gears 5.0 mm (fixed to the sensor shaft).
- **Shaft spacings** include 0.15 mm extra for printing.

`gen/make_gears.py` makes the files (Python 3.12 with `cadquery-ocp-novtk`).
