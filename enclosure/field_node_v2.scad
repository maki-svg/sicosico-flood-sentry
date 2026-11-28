/*
 LoRa Field Node V2 -- coordinated enclosure, rain mount and elevated solar kit.
 Authoring dimensions in millimeters. Printed STL parts use Z-up / flat on bed.
 Intended outdoors with ASA, stainless hardware, a correctly fitted gasket,
 certified cable glands and a SEPARATE, load-rated bridge/railing attachment.
 NOT IP-rated or structural certified as a printed product.

 Part selector: "field_node_front", "field_node_rear", "rain_sensor_side_mount",
 "solar_crossbar", "solar_leg_low", "solar_leg_high", "solar_frame_clip",
 "solar_end_stop",
 "assembly_preview" (view only).
 Print counts: 1,1,1,2,2,2,4,2 respectively.
*/
part = "field_node_front";
$fn = 72;

// ---- Enclosure / sealing ----
box_L = 158;
box_W = 90;
body_H = 69;
cover_T = 6;
wall = 3.2;
floor_T = 3.5;
corner_R = 6;
upper_rim_h = 7;
upper_rim_inner_offset = 5.5;  // thickness of wall at sealing lip
lid_clearance = 0.35;
lid_locating_depth = 2.6;
lid_locating_wall = 2.3;
gasket_d = 2.0;              // separate silicone cord, not included in STL
gasket_groove_w = 2.3;
gasket_groove_depth = 1.5;
gasket_groove_outer_L = 155.2;
gasket_groove_outer_W = 87.2;
gasket_groove_outer_R = 4.9;
cover_screw_pitch = [138,70]; // centers x +/-69, y +/-35
lid_screw_d = 3.6;
lid_head_d = 6.6;
lid_head_depth = 2.4;
body_insert_pocket_d = 4.2;
body_insert_depth = 5.2;
body_post_d = 12.0;

// ---- Cable ports / modules ----
gland_x = [-45,-17,11];
gland_y = -box_W/2;
gland_z = 25;
gland_hole_d = 13.0; // PG7 bulkhead; verify actual fitting
sma_hole_d = 7.0;
sma_z = 42;
shield_pitch_x = [-70,20];
shield_pitch_y = [-10.5,10.5];
shield_boss_h = 4.0;
shield_boss_d = 8.0;
shield_pilot_d = 2.1; // M2.5 screw pilot; customize for insert
jsn_x = [36.5,71.5];
jsn_boss_h = 3.5;
jsn_boss_d = 8.0;
jsn_pilot_d = 2.6;
adapter_pitch = [64,49];
adapter_top_z = 34;
adapter_post_d = 10.0;
adapter_insert_d = 4.2;
adapter_insert_depth = 5.2;

// ---- Exterior lugs (the mounting holes DO NOT enter the enclosure) ----
solar_lug_x = 55;
solar_lug_y = 63; // moves feet outside the removable cover perimeter
solar_lug_d = 18;
solar_lug_base_z = 57;
solar_lug_h = body_H - solar_lug_base_z;
solar_lug_hole_d = 4.6;
rain_lug_x = 89; // gives the rain arm clearance to the cover
rain_lug_y = 22;
rain_lug_d = 22;
rain_lug_base_z = 56;
rain_lug_h = body_H - rain_lug_base_z;
rain_lug_hole_d = 4.6;

// ---- Solar mounting ----
panel_L = 238;
panel_W = 140;
panel_T = 17;
panel_clearance = 0.7;
solar_angle = 12;                 // angle toward +Y, runoff toward -Y
solar_beam_x = 55;               // print 2 identical beams
solar_beam_L = 190;              // local Y axis length
solar_beam_W = 22;              // local X axis width
solar_beam_T = 8;
solar_bolt_y = solar_lug_y / cos(solar_angle);
solar_clip_y = 82;
solar_m4_d = 4.6;
solar_nut_af = 7.3;              // hex pocket, M4 nut, verify hardware
solar_nut_depth = 4.2;
solar_leg_foot_x = 34;
solar_leg_foot_y = 32;
solar_leg_foot_h = 8;
solar_leg_top_x = 20;
solar_leg_top_y = 20;
solar_leg_low_z = 34;            // Z above top of enclosure solar tabs
solar_leg_high_z = solar_leg_low_z + 2 * solar_lug_y * tan(solar_angle);
solar_m4_insert_d = 5.7;        // verify insert datasheet/test coupon
solar_m4_insert_depth = 6.2;
solar_clip_base_x = 22;
solar_clip_base_y = 30;
solar_clip_base_t = 4.5;
solar_clip_wall_t = 4;
solar_clip_gap = 0.7;
solar_clip_lip_t = 4;
solar_clip_slot_len = 10;
solar_end_stop_bolt_y = 12;
solar_end_stop_L = 78;
solar_end_stop_W = 38;
solar_end_stop_T = 4.5;
solar_end_stop_wall_x = 65;
solar_end_stop_wall_t = 4;

// ---- Rain PCB and mount ----
rain_center_x = 170;
rain_center_y = 0;
rain_board_L = 54;
rain_board_W = 40;
rain_hole_pitch = [48,34];
rain_angle = 20;
rain_wedge_x0 = 136;
rain_wedge_x1 = 204;
rain_wedge_y = 27;
rain_top_center_z = 18;
rain_arm_t = 8;
rain_mount_hole_d = 4.6;
rain_insert_d = 4.2;    // M3 heat-set insert, verify manufacturer
rain_insert_depth = 5.0;
rain_boss_d = 9;
rain_boss_h = 5.2;
rain_wire_d = 8;

// Helpers: rectangles have rounded OUTER corners, cylinder holes >= 72 facets.
module rr(l,w,r,h) {
    linear_extrude(height=h)
        offset(r=r) square([l-2*r,w-2*r],center=true);
}
module rr_ring(outer_l,outer_w,outer_r,inner_l,inner_w,inner_r,h){
    difference(){
        rr(outer_l,outer_w,outer_r,h);
        translate([0,0,-0.1])rr(inner_l,inner_w,inner_r,h+0.2);
    }
}
module slot2d(len,width){hull(){translate([0,-(len-width)/2])circle(d=width);
                                    translate([0,(len-width)/2])circle(d=width);}}

module field_node_front(){
 difference(){
  union(){
   // Main open-topped housing, continuous floor
   difference(){
     rr(box_L,box_W,corner_R,body_H);
     translate([0,0,floor_T])rr(box_L-2*wall,box_W-2*wall,corner_R-wall/2,body_H+1);
   }
   // Thickened sealing rim in top 7 mm, leaving an uninterrupted sealing land
   translate([0,0,body_H-upper_rim_h])
     rr_ring(box_L-2*wall+0.5,box_W-2*wall+0.5,corner_R-wall/2,
            box_L-2*upper_rim_inner_offset,box_W-2*upper_rim_inner_offset,
            corner_R-2,upper_rim_h);
   // Lid screw posts tied into enclosure floor and sealing rim
   for(x=[-cover_screw_pitch[0]/2,cover_screw_pitch[0]/2],
       y=[-cover_screw_pitch[1]/2,cover_screw_pitch[1]/2])
        translate([x,y,floor_T]) cylinder(d=body_post_d,h=body_H-floor_T);
   // Battery shield on lower level
   for(x=shield_pitch_x,y=shield_pitch_y)
        translate([x,y,floor_T]) cylinder(d=shield_boss_d,h=shield_boss_h);
   // JSN-SR04T board on lower level
   for(x=jsn_x)
        translate([x,0,floor_T]) cylinder(d=jsn_boss_d,h=jsn_boss_h);
   // 4 tall standoffs carry terminal adapter above the battery shield
   for(x=[-adapter_pitch[0]/2,adapter_pitch[0]/2],
       y=[-adapter_pitch[1]/2,adapter_pitch[1]/2])
        translate([x,y,floor_T]) cylinder(d=adapter_post_d,h=adapter_top_z-floor_T);
   // External load-bearing solar tabs; no screw holes through sealed walls
   for(x=[-solar_lug_x,solar_lug_x], sy=[-1,1])
      hull(){
        translate([x,sy*(box_W/2+4),solar_lug_base_z])cylinder(d=14,h=solar_lug_h);
        translate([x,sy*solar_lug_y,solar_lug_base_z])cylinder(d=solar_lug_d,h=solar_lug_h);
      }
   // Two exterior screw tabs for detached rain-sensing bracket
   for(y=[-rain_lug_y,rain_lug_y])
      hull(){
       translate([box_L/2+4,y,rain_lug_base_z])cylinder(d=16,h=rain_lug_h);
       translate([rain_lug_x,y,rain_lug_base_z])cylinder(d=rain_lug_d,h=rain_lug_h);
      }
  }
  // Four blind M3 heat-set pockets (lid screws); not through electronics floor
  for(x=[-cover_screw_pitch[0]/2,cover_screw_pitch[0]/2],
      y=[-cover_screw_pitch[1]/2,cover_screw_pitch[1]/2])
      translate([x,y,body_H-body_insert_depth])cylinder(d=body_insert_pocket_d,h=body_insert_depth+0.3);
  // Battery M2.5 blind pilots
  for(x=shield_pitch_x,y=shield_pitch_y)
      translate([x,y,floor_T+shield_boss_h-4.0])cylinder(d=shield_pilot_d,h=4.2);
  // JSN M3 blind pilots
  for(x=jsn_x)
      translate([x,0,floor_T+jsn_boss_h-3.1])cylinder(d=jsn_pilot_d,h=3.3);
  // Four adapter M3 heat-set insert pockets on elevated standoffs
  for(x=[-adapter_pitch[0]/2,adapter_pitch[0]/2],
      y=[-adapter_pitch[1]/2,adapter_pitch[1]/2])
       translate([x,y,adapter_top_z-adapter_insert_depth])cylinder(d=adapter_insert_d,h=adapter_insert_depth+0.3);
  // PG7 cable glands in front (-Y) wall, three real cut holes
  for(x=gland_x)
      translate([x,-box_W/2-1.3,gland_z])rotate([-90,0,0])cylinder(d=gland_hole_d,h=wall+3.3);
  // SMA bulkhead on left end, away from rain bracket
  translate([-box_L/2-1.2,0,sma_z])rotate([0,90,0])cylinder(d=sma_hole_d,h=wall+3.4);
  // Four exterior through-holes on solar tabs, no cavity penetration
  for(x=[-solar_lug_x,solar_lug_x],y=[-solar_lug_y,solar_lug_y])
     translate([x,y,solar_lug_base_z-0.3])cylinder(d=solar_lug_hole_d,h=solar_lug_h+0.6);
  // Two rain arm through-holes on exterior tabs
  for(y=[-rain_lug_y,rain_lug_y])
     translate([rain_lug_x,y,rain_lug_base_z-0.3])cylinder(d=rain_lug_hole_d,h=rain_lug_h+0.6);
 }
}

module rear_cover_assembly(){
 difference(){
  union(){
    rr(box_L,box_W,corner_R,cover_T);
    // Inward segmented locating lip: relieved at each corner screw post
    translate([0,0,-lid_locating_depth])
      difference(){
       rr_ring(box_L-2*upper_rim_inner_offset-2*lid_clearance,
               box_W-2*upper_rim_inner_offset-2*lid_clearance,corner_R-2,
               box_L-2*upper_rim_inner_offset-2*lid_clearance-2*lid_locating_wall,
               box_W-2*upper_rim_inner_offset-2*lid_clearance-2*lid_locating_wall,
               corner_R-2.2,lid_locating_depth+0.08);
       for(x=[-cover_screw_pitch[0]/2,cover_screw_pitch[0]/2],
           y=[-cover_screw_pitch[1]/2,cover_screw_pitch[1]/2])
           translate([x,y,-0.1])cylinder(d=17,h=lid_locating_depth+0.3);
      }
  }
  // Real 2.3mm wide continuous underside groove for a 2mm silicone cord
  translate([0,0,-0.05])
   rr_ring(gasket_groove_outer_L,gasket_groove_outer_W,gasket_groove_outer_R,
          gasket_groove_outer_L-2*gasket_groove_w,
          gasket_groove_outer_W-2*gasket_groove_w,
          gasket_groove_outer_R-gasket_groove_w,
          gasket_groove_depth+0.05);
  // M3 holes and recessed heads, nothing else through lid
  for(x=[-cover_screw_pitch[0]/2,cover_screw_pitch[0]/2],
      y=[-cover_screw_pitch[1]/2,cover_screw_pitch[1]/2]){
      translate([x,y,-lid_locating_depth-0.2])cylinder(d=lid_screw_d,h=cover_T+lid_locating_depth+0.4);
      translate([x,y,cover_T-lid_head_depth])cylinder(d=lid_head_d,h=lid_head_depth+0.2);
  }
 }
}
// This orientation has flat OUTER lid face on the bed at Z=0.
module field_node_rear(){translate([0,0,cover_T])rotate([180,0,0])rear_cover_assembly();}

// Wedge under rain PCB with exact sloped top; +Y is the high side.
function rain_top(y) = rain_top_center_z + y*tan(rain_angle);
module rain_wedge(){
 x0=rain_wedge_x0; x1=rain_wedge_x1; y=rain_wedge_y;
 polyhedron(
   points=[[x0,-y,0],[x1,-y,0],[x1,y,0],[x0,y,0],
           [x0,-y,rain_top(-y)],[x1,-y,rain_top(-y)],
           [x1,y,rain_top(y)],[x0,y,rain_top(y)]],
   faces=[[3,2,1,0],[4,5,6,7],[0,1,5,4],
          [1,2,6,5],[2,3,7,6],[3,0,4,7]]);
}
module rain_sensor_side_mount(){
 difference(){
   union(){
    // Two FULLY JOINED mounting arms, rather than disconnected solids
    for(y=[-rain_lug_y,rain_lug_y]) {
      hull(){
        translate([rain_lug_x,y,0]) cylinder(d=17,h=rain_arm_t);
        translate([146,y*0.94,0]) cylinder(d=17,h=rain_arm_t);
      }
      // Tapered ribs reinforce arms without blocking M4 screw heads
      hull(){
        translate([106,y,0])cylinder(d=11,h=15);
        translate([129,y*0.95,0])cylinder(d=11,h=8);
      }
    }
    rain_wedge();
    // Standoff bosses normal to the sloped sensor plane
    translate([rain_center_x,rain_center_y,rain_top_center_z])rotate([rain_angle,0,0])
      for(x=[-rain_hole_pitch[0]/2,rain_hole_pitch[0]/2],
          y=[-rain_hole_pitch[1]/2,rain_hole_pitch[1]/2])
        translate([x,y,-0.5])cylinder(d=rain_boss_d,h=rain_boss_h+0.5);
   }
   // M4 bracket mount holes, aligned exactly with enclosure external tabs
   for(y=[-rain_lug_y,rain_lug_y])
     translate([rain_lug_x,y,-0.5])cylinder(d=rain_mount_hole_d,h=26);
   // M3 inserts into four angled standoffs (blind, not open through platform)
   translate([rain_center_x,rain_center_y,rain_top_center_z])rotate([rain_angle,0,0])
      for(x=[-rain_hole_pitch[0]/2,rain_hole_pitch[0]/2],
          y=[-rain_hole_pitch[1]/2,rain_hole_pitch[1]/2])
        translate([x,y,rain_boss_h-rain_insert_depth])cylinder(d=rain_insert_d,h=rain_insert_depth+0.3);
   // Center cable passage, through whole wedge
   translate([rain_center_x,rain_center_y,-0.4])cylinder(d=rain_wire_d,h=34);
   // two small slots to route strain-relief ties into base of platform
   for(x=[149,158])translate([x,-17,-0.3])cube([2.6,7,32],center=false);
 }
}

// Leg: a wide captive-insert foot and a tapered upright with 12deg top saddle.
// Body tabs at +/-Y have the same Z; low at -Y, high at +Y.
module solar_leg(top_z){
 difference(){
  union(){
    // rounded robust foot: bolts inserted upward from BELOW body tabs
    rr(solar_leg_foot_x,solar_leg_foot_y,4,solar_leg_foot_h);
    // tapered tower with matching inclined top surface
    polyhedron(points=[
     [-15,-13,solar_leg_foot_h],[15,-13,solar_leg_foot_h],
     [15,13,solar_leg_foot_h],[-15,13,solar_leg_foot_h],
     [-solar_leg_top_x/2,-solar_leg_top_y/2,top_z-(solar_leg_top_y/2)*tan(solar_angle)],
     [solar_leg_top_x/2,-solar_leg_top_y/2,top_z-(solar_leg_top_y/2)*tan(solar_angle)],
     [solar_leg_top_x/2,solar_leg_top_y/2,top_z+(solar_leg_top_y/2)*tan(solar_angle)],
     [-solar_leg_top_x/2,solar_leg_top_y/2,top_z+(solar_leg_top_y/2)*tan(solar_angle)]],
     faces=[[3,2,1,0],[4,5,6,7],[0,1,5,4],[1,2,6,5],[2,3,7,6],[3,0,4,7]]);
  }
  // underside M4 heat-set insert pocket for TAB bolt, blind
  translate([0,0,-0.1])cylinder(d=solar_m4_insert_d,h=solar_m4_insert_depth+0.1);
  // M4 insert pocket normal to sloped face for BOLTING crossbar to post
  translate([0,0,top_z])rotate([solar_angle,0,0])
    translate([0,0,-solar_m4_insert_depth])cylinder(d=solar_m4_insert_d,h=solar_m4_insert_depth+0.3);
 }
}
module solar_crossbar(){
 difference(){
  translate([-solar_beam_W/2,-solar_beam_L/2,0])cube([solar_beam_W,solar_beam_L,solar_beam_T]);
  // leg-to-crossbar M4 bolts: same local coordinates after 12deg assembly tilt
  for(y=[-solar_bolt_y,solar_bolt_y])
     translate([0,y,-0.2])cylinder(d=solar_m4_d,h=solar_beam_T+0.4);
  // clips: M4 bolt and captive nut below the beam
  for(y=[-solar_clip_y,solar_clip_y]){
     translate([0,y,-0.2])cylinder(d=solar_m4_d,h=solar_beam_T+0.4);
     translate([0,y,-0.2])cylinder(d=solar_nut_af/cos(30),h=solar_nut_depth+0.2,$fn=6);
  }
  // Two bolts to a removable longitudinal end stop: prevents panel X sliding
  for(y=[-solar_end_stop_bolt_y,solar_end_stop_bolt_y]){
    translate([0,y,-0.2])cylinder(d=solar_m4_d,h=solar_beam_T+0.4);
    translate([0,y,-0.2])cylinder(d=solar_nut_af/cos(30),h=solar_nut_depth+0.2,$fn=6);
  }
 }
}
// Print 4, orient two clips 180deg around Z to catch opposite panel edges.
module solar_frame_clip(){
 difference(){
   union(){
    // Flat shoe: under panel's framed edge near Y=-12
    translate([-solar_clip_base_x/2,-19,0])cube([solar_clip_base_x,solar_clip_base_y,solar_clip_base_t]);
    // Outer wall: panel edge sits near relative Y=-12, with ~1mm edge clearance
    translate([-solar_clip_base_x/2,-11,solar_clip_base_t])
      cube([solar_clip_base_x,4,panel_T+solar_clip_gap]);
    // Small inward retaining lip, touches only ~6mm of the panel's border
    translate([-solar_clip_base_x/2,-18,solar_clip_base_t+panel_T+solar_clip_gap])
      cube([solar_clip_base_x,11,solar_clip_lip_t]);
   }
   // adjustable M4 slot through foot, isolated outside the panel footprint
   translate([0,2,-0.2]) linear_extrude(height=solar_clip_base_t+0.4)
       slot2d(solar_clip_slot_len,solar_m4_d);
 }
}


// Print two copies, rotate one 180 degrees around Z to constrain the panel's
// opposite short edges. Two M4 bolts join the stop to each crossbar.
module solar_end_stop(){
 difference(){
   union(){
     // Deck extends outward from crossbar center to the 238mm panel's X edge
     translate([-9,-solar_end_stop_W/2,0])
       cube([solar_end_stop_L,solar_end_stop_W,solar_end_stop_T]);
     // Upright outside the panel edge, approx 1 mm running clearance
     translate([solar_end_stop_wall_x,-solar_end_stop_W/2,solar_end_stop_T])
       cube([solar_end_stop_wall_t,solar_end_stop_W,panel_T+solar_clip_gap]);
     // Captive upper hook overlapping a narrow strip of the frame border
     translate([solar_end_stop_wall_x-6,-solar_end_stop_W/2,
                solar_end_stop_T+panel_T+solar_clip_gap])
       cube([solar_end_stop_wall_t+6,solar_end_stop_W,solar_clip_lip_t]);
   }
   // Through fasteners on the perpendicular beam; nut pockets are in beam
   for(y=[-solar_end_stop_bolt_y,solar_end_stop_bolt_y])
      translate([0,y,-0.2])cylinder(d=solar_m4_d,h=solar_end_stop_T+0.4);
 }
}

module assembly_preview(){
 color("#adb5bd")field_node_front();
 color("#f0f0ee")translate([0,0,body_H])rear_cover_assembly();
 // four mounted solar risers on exterior tabs
 for(x=[-solar_beam_x,solar_beam_x]){
  color("#64748b")translate([x,-solar_lug_y,body_H])solar_leg(solar_leg_low_z);
  color("#64748b")translate([x,solar_lug_y,body_H])solar_leg(solar_leg_high_z);
  // two tilted beams, underside plane at Z = body_H + average leg center heights
  color("#64748b")translate([x,0,body_H+(solar_leg_low_z+solar_leg_high_z)/2])
     rotate([solar_angle,0,0])solar_crossbar();
  color("#4b5563")translate([x,0,body_H+(solar_leg_low_z+solar_leg_high_z)/2])
     rotate([solar_angle,0,0])translate([0,0,solar_beam_T])
     rotate([0,0,x<0?180:0])solar_end_stop();
  for(s=[-1,1]){
    color("#4b5563")translate([x,0,body_H+(solar_leg_low_z+solar_leg_high_z)/2])
      rotate([solar_angle,0,0])
      translate([0,s*solar_clip_y,solar_beam_T])
      rotate([0,0,s<0?180:0]) solar_frame_clip();
  }
 }
 // A thin, translucent proxy approximates panel placement. NOT included in any print STL.
 color([0.07,0.24,0.34,0.35])
 translate([0,0,body_H+(solar_leg_low_z+solar_leg_high_z)/2])
 rotate([solar_angle,0,0])translate([0,0,solar_beam_T+solar_clip_base_t])
   translate([-panel_L/2,-panel_W/2,0])cube([panel_L,panel_W,panel_T]);
 color("#2e7d59")translate([0,0,body_H])rain_sensor_side_mount();
}

if(part=="field_node_front")field_node_front();
else if(part=="field_node_rear")field_node_rear();
else if(part=="rain_sensor_side_mount")rain_sensor_side_mount();
else if(part=="solar_crossbar")solar_crossbar();
else if(part=="solar_leg_low")solar_leg(solar_leg_low_z);
else if(part=="solar_leg_high")solar_leg(solar_leg_high_z);
else if(part=="solar_frame_clip")solar_frame_clip();
else if(part=="solar_end_stop")solar_end_stop();
else if(part=="assembly_preview")assembly_preview();

echo(str("Solar leg heights (at centers): low=",solar_leg_low_z," mm, high=",solar_leg_high_z," mm"));
echo(str("Enclosure total nominal Z: ",body_H+cover_T," mm"));
echo(str("Battery shield upper Z: ",floor_T+shield_boss_h+21," mm"));
echo(str("Terminal adapter upper Z: ",adapter_top_z+25," mm, remaining inside body: ",body_H-(adapter_top_z+25)," mm"));
