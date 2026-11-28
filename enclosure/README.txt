FIELD NODE V2 — PRINTABLE MATCHED ASSEMBLY (mm)
================================================
PURPOSE: replace earlier prototype housing, lid, solar cradle and rain mount.
Solar framed panel: 238 x 140 x 17 mm (assumed rigid with safe edge frame).
Rain-sensing PCB: 54 x 40 mm, holes 48 x 34 mm (verify actual PCB).

IMPORTANT STATUS
----------------
Eight PART TYPES have been rendered to BINARY STL and checked as watertight,
single connected meshes. This is a TEST-FIT PROTOTYPE, not a certified IP65
or wind-load-rated enclosure. There has been no physical test, thermal test,
seal test, bridge safety approval or test fit with your exact electronic modules.
Never rely on plastic components alone above traffic or people: use structural
metal mounting hardware and an independent metal safety tether for the panel.

FILES / PRINT QUANTITIES
------------------------
1 x field_node_front.stl            enclosure body, height 69 mm
1 x field_node_rear.stl             removable lid, 6 mm + locating lip
1 x rain_sensor_side_mount.stl     one-piece, 20 degree sloped right-side mount
2 x solar_crossbar.stl             190 mm long perpendicular beams
2 x solar_leg_low.stl              low (-Y) risers
2 x solar_leg_high.stl             high (+Y) risers
4 x solar_frame_clip.stl           clips on both long-side edges
2 x solar_end_stop.stl             positive stops at x ends, print 2
= 15 physical printed objects total; 8 distinct STL files.
field_node_v2.scad is the editable parameterized OpenSCAD source.

WHY THE BODY HEIGHT CHANGED
---------------------------
The original 60mm outside height was not practical for stacked components.
New overall body+lid is 158 x 90 x 75 mm (69 + 6). Cavity lower floor Z=3.5.
Battery shield mounting top Z=7.5, nominal shield top Z=28.5.
Terminal adapter standoffs top Z=34, adapter assumed height 25 -> top Z=59.
Nominal clearance to unsealed lid underside at Z=69 is 10 mm (before actual
cables, heads and board tolerances). Measure your adapter before production.

MOUNTED GEOMETRY (relative to body center)
-------------------------------------------
Box X +-79, Y +-45. Solar-body fastener centers: X +-55, Y +-63.
Rain-body fastener centers: X +89, Y +-22. Holes are genuine 4.6 mm bores
in EXTERIOR tabs, outside the cover gasket.
Solar panel centered at X 0, Y 0; tilted +12 degrees in Y, low edge -Y.
Panel plane gap from lid >= about 35 mm at its low edge (nominal).
Rain PCB center X=170, Y=0; spans X=143..197. Panel ends at X=119;
board's nearest nominal edge is 24 mm beyond panel footprint in X.
PCB surface tilts 20 degrees in Y. Avoid runoff or dripping off panel edge
onto PCB; position so sunlight, splash and rainfall reach the plate naturally.

FASTENERS (VERIFY ACTUAL SIZES)
-------------------------------
4 x M3 heat-set inserts for lid posts (4.2 mm pockets, 5.2 mm deep)
4 x M3 inserts for the adapter standoffs (assumed 64 x 49 pitch)
4 x M3 inserts for rain sensor PCB (4.2 mm pockets)
8 x M4 heat-set inserts total for four solar legs (one bottom, one top each)
8 x standard M4 hex nuts for two crossbars (four clips + four end-stop bolts)
4 x M3 lid screws; 4 x M3 adapter screws; 4 x M3 PCB screws
4 x M4 tab-to-foot bolts, fitted upward through enclosure tabs
4 x M4 crossbar-to-leg bolts
4 x M4 edge-clip bolts
4 x M4 end-stop bolts
2 x M4 rain-bracket bolts + washers + nuts (mount from above)
2mm silicone gasket cord, approximately 0.5m (fit/test joint)
3 x correctly-sized IP-rated PG7 glands; 1 x SMA bulkhead fitting/gasket;
additional fasteners for JSN board and shield, sealing washers, cable ties,
UV-resistant cable jacket, metal backup frame and an independent safety tether.

ASSEMBLY
--------
1. Print all parts. Test a short sample of 4.2 and 5.7mm insert pockets.
2. Install M3 inserts in four lid posts and four adapter posts; M4 inserts in
   both ends of all four solar legs; M3 inserts in the 4 rain board bosses.
3. Mount shield at X=-25, Y=0, below adapter; mount JSN board near right wall.
   Mount adapter onto tall posts only after checking battery access/wiring.
4. Feed all three cables through three real 13mm front wall holes with PG7
   glands; SMA bulkhead in 7mm LEFT wall hole. Tighten glands and add drip loops.
5. Seat a tested 2mm silicone cord in the continuous groove under the lid.
   Confirm no wires cross the gasket. Close lid using 4 M3 screws/washers.
6. Attach two low solar risers at Y=-63 and two high risers at Y=+63. The
   M4 screws go UP through the body lugs into inserts in the leg feet.
7. At X=-55 and +55, attach a solar crossbar to its pair of risers with
   M4 bolts going DOWN into the leg-top inserts. Orient at +12deg.
8. Place solar panel underside on the four clip support shelves; secure 4
   solar_frame_clip pieces with M4 bolts/nuts at beam Y=+-82. Opposite ends
   use the same STL rotated 180 degrees. Add soft nonconductive edge pads.
9. Attach 2 solar_end_stop parts at beam center Y=+-12 bolt holes, one
   pointing left and the other pointing right. They prevent X-axis sliding.
   NEVER tighten hooks against exposed panel glass or photovoltaic cells.
10. Bolt the rain mount to X=+89, Y=+-22 on external body tabs. Install PCB
    on 4 sloped M3 bosses. Route its wire to a PG7 using sealed routing.
11. Mount complete node to independently rated metal rail support. Use a
    metal retention cable/tether for the panel and node, off public walkways.
12. Hose/spray-test enclosure UNPOWERED, then inspect for leaks; test power,
    sensor accuracy, clearances, solar charging and bridge vibrations safely.

PRINT ORIENTATION AND SETTINGS
------------------------------
ASA recommended (PETG only if heat/UV risks are controlled), dry filament.
Layer 0.20mm; 5-6 walls/perimeters; 6 top/bottom layers; 40-50% gyroid infill;
8-12mm brim on enclosure and tall legs, tuned extrusion, modest cooling.
Housing: floor down, open top up. Lid: flat EXTERIOR face down (STL pre-oriented).
Rain arm: broad flat bottom down. Solar beams: broad flat side down.
Solar legs: wide foot down. Clips / end stops: flat foot down; inspect
cantilevered hook lips for localized supports or rotate for easier printing.
The horizontal 13mm gland holes may need localized tree supports or post-print
light deburring; DO NOT change their final diameter without checking glands.
Calibrate insert pocket sizes and all holes on a small coupon before the full
ASA print. No FDM print automatically qualifies for an IP rating.

COMPATIBILITY
-------------
These V2 files REPLACE the previous 60mm front/rear and long solar cradle.
Do not combine with the old rain bracket or old solar cradle: tab patterns,
heights and lid sealing strategy are different. The older internal tray is
NOT fit-verified within this taller body; V2 has integrated module supports.

KNOWN LIMITATIONS / VERIFY
--------------------------
1. The ESP32 38-pin terminal adapter dimensions and holes are assumed.
2. Confirm the 17mm framed panel has sturdy margins for 6mm overlapping lips.
   Do not clamp thin laminate or glass; use panel manufacturer's frame holes
   or rated metal frame clamps instead when appropriate.
3. Solar wind load and structural bridge interface must be independently
   engineered. Printed ASA brackets and small screws may be inadequate.
4. Gasket, gland, SMA, fastener and cable sealing require real leak testing.
5. Outdoor rain-sensing boards corrode; consider replaceable sensing PCBs.
6. This is a weather-resistance design concept, not proof of IP65 performance.
