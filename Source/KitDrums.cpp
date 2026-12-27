#include "KitDrums.h"
#include "KitLive.h"
#include "KitBrowser.h"

namespace ts::kit
{
struct DrumTrim { const char* name; float db; };
#include "DrumTrims.inc"

// The modelled drums, a few lines each: every layer is a Live (KitLive.h). Then the kits made of them, a drum for each pad;
// "Name@5" is five semitones up, "-" after the hats is the same pair of hats, pedalled and open.
const std::vector<Drum>& drums()
{
    static const std::vector<Drum> d {
    { "Night Shift", "Kicks", "industrial,punchy,tight,dark", {
        "wave=Basic shapes/Basic Shapes;pos=0;drift=0;keytrack=0;env=Thud;punch=55;ftype=LP 24;cutoff=2600;level=-3;tune=-16;drop=30;droptime=42;decay=240",
        "object=War drum;env=Thud;punch=70;tune=-7;decay=150;level=-9;size=60",
        "wave=Digital/Noise Spectrum Bright;noise=70;env=Click;decay=14;ftype=Band;cutoff=3200;punch=80;level=-16" },
      "transient:40,-10,20,0;clipper:4,-1,40,-1" },
    { "Buried Generator", "Kicks", "industrial,distorted,heavy,deep", {
        "wave=Basic shapes/Basic Shapes;pos=0;drift=0;keytrack=0;env=Thud;punch=55;ftype=LP 24;cutoff=2600;level=-3;tune=-18;drop=24;droptime=60;decay=420;dirt=Tube;fdrive=45",
        "object=Struck girder;material=80;env=Thud;ring=.6;tune=-12;env=Thud;decay=140;level=-10",
        "wave=Digital/Noise Spectrum Bright;noise=70;env=Click;decay=14;ftype=Band;cutoff=3200;punch=80;level=-15" },
      "drive:60,45,1,-4,0.7;clipper:5,-1,30,-2" },
    { "Slab", "Kicks", "cinematic,huge,deep,organic", {
        "object=War drum;env=Thud;punch=70;tune=-14;size=82;decay=520;force=95;level=-3",
        "wave=Basic shapes/Basic Shapes;pos=0;drift=0;keytrack=0;env=Thud;punch=55;ftype=LP 24;cutoff=2600;level=-3;tune=-19;drop=10;droptime=90;decay=600;level=-6",
        "object=Bone marimba;env=Hammer;ring=.3;punch=60;tune=-12;env=Click;level=-14" },
      "transient:30,10,0,0;reverb:55,1.4,60,8,0.16" },
    { "Fist", "Kicks", "punchy,tight,organic,dry", {
        "object=War drum;env=Thud;punch=70;tune=-10;size=55;material=26;decay=170;punch=95;level=-3",
        "wave=Basic shapes/Basic Shapes;pos=0;drift=0;keytrack=0;env=Thud;punch=55;ftype=LP 24;cutoff=2600;level=-3;tune=-15;drop=18;droptime=30;decay=160;level=-7",
        "object=Bone marimba;env=Hammer;ring=.3;punch=60;env=Click;level=-12;ring=.1" },
      "transient:55,-25,20,0;clipper:3,-1,50,0" },
    { "Undertow Eight", "Kicks", "trap,deep,synthetic,sustained", {
        "wave=Basic shapes/Basic Shapes;pos=0;drift=0;keytrack=0;env=Thud;punch=55;ftype=LP 24;cutoff=2600;level=-3;tune=-19;drop=22;droptime=50;env=Slab drop;decay=1900;level=-2;dirt=Warm;fdrive=40",
        "wave=Digital/Noise Spectrum Bright;noise=70;env=Click;decay=14;ftype=Band;cutoff=3200;punch=80;level=-17" },
      "clipper:6,-1,60,-2" },
    { "Growling Eight", "Kicks", "trap,deep,distorted,aggressive", {
        "wave=Basic shapes/Basic Shapes;pos=0;drift=0;keytrack=0;env=Thud;punch=55;ftype=LP 24;cutoff=2600;level=-3;tune=-19;drop=26;droptime=45;env=Slab drop;decay=1500;dirt=Fold;fdrive=38;level=-3",
        "wave=Aggressive/FM Doom;tune=-19;drop=26;droptime=45;env=Slab drop;decay=900;cutoff=420;level=-13" },
      "drive:75,40,2,-6,0.5;clipper:6,-1,40,-2" },
    { "Doom Furnace", "Kicks", "doom,metal,heavy,distorted", {
        "object=War drum;env=Thud;punch=70;tune=-15;size=76;decay=380;dirt=Fuzz;fdrive=32;level=-4",
        "wave=Basic shapes/Basic Shapes;pos=0;drift=0;keytrack=0;env=Thud;punch=55;ftype=LP 24;cutoff=2600;level=-3;tune=-19;drop=14;droptime=50;decay=420;level=-5",
        "object=Struck girder;env=Hammer;ring=1.4;punch=50;env=Click;level=-14;tune=-5" },
      "drive:50,40,2,-5,0.5;eq:4,-4,420,3" },
    { "Blast Door", "Kicks", "trailer,huge,metallic,heavy", {
        "wave=Basic shapes/Basic Shapes;pos=0;drift=0;keytrack=0;env=Thud;punch=55;ftype=LP 24;cutoff=2600;level=-3;tune=-17;drop=28;droptime=55;decay=480",
        "object=Struck girder;env=Hammer;ring=1.4;punch=50;tune=-17;size=88;env=Thud;decay=420;level=-7",
        "object=Room-sized membrane;env=Detonation;level=-4;high=900;tune=-14;decay=600;level=-8" },
      "transient:45,0,20,0;reverb:80,2.2,50,12,0.18" },
    { "Piston One", "Kicks", "industrial,mechanical,tight,metallic", {
        "wave=Basic shapes/Basic Shapes;pos=0;drift=0;keytrack=0;env=Thud;punch=55;ftype=LP 24;cutoff=2600;level=-3;tune=-14;drop=34;droptime=28;decay=130",
        "object=Struck pipe;env=Hammer;ring=1;punch=50;width=130;tune=-19;env=Needle;decay=70;ring=.3;level=-8",
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;env=Click;cutoff=3500;level=-14" },
      "crush:10,16000,20,0,0.4;clipper:4,-1,30,-1" },
    { "Ribcage", "Kicks", "organic,tribal,dark,roomy", {
        "object=War drum;env=Thud;punch=70;tune=-12;material=18;size=64;decay=260;rough=60;level=-3",
        "object=Bone marimba;env=Hammer;ring=.3;punch=60;tune=-17;ring=.4;env=Thud;level=-9",
        "wave=Basic shapes/Basic Shapes;pos=0;drift=0;keytrack=0;env=Thud;punch=55;ftype=LP 24;cutoff=2600;level=-3;tune=-17;drop=8;decay=260;level=-9" },
      "reverb:40,0.9,55,4,0.14" },
    { "Glass Jaw", "Kicks", "electronic,synthetic,punchy,clean", {
        "wave=Basic shapes/Basic Shapes;pos=0;drift=0;keytrack=0;env=Thud;punch=55;ftype=LP 24;cutoff=2600;level=-3;tune=-13;drop=40;droptime=24;decay=210;level=-2",
        "wave=Digital/PD Saw Pulse;tune=-13;drop=36;droptime=20;env=Click;decay=40;cutoff=2400;level=-14" },
      "transient:35,0,0,0" },
    { "Hydraulic Kick", "Kicks", "industrial,crushed,heavy,mechanical", {
        "wave=Basic shapes/Basic Shapes;pos=0;drift=0;keytrack=0;env=Thud;punch=55;ftype=LP 24;cutoff=2600;level=-3;tune=-17;drop=20;droptime=70;decay=320;dirt=Crush;fdrive=30",
        "object=Anchor chain;env=Hammer;ring=.8;tune=-12;env=Thud;level=-10",
        "object=War drum;env=Thud;punch=70;tune=-12;decay=180;level=-7" },
      "punish:55,70,45,-4;clipper:3,-1,30,0" },
    { "Tin Tooth", "Snares", "tight,punchy,metallic,dry", {
        "object=Tin skin;tune=-5;env=Hammer;decay=230;chaos=60;rough=60;punch=80;width=130;level=-4;level=-3",
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;decay=130;ftype=HP 12;cutoff=1800;level=-10",
        "wave=Basic shapes/Basic Shapes;pos=0;drift=0;keytrack=0;env=Thud;punch=55;ftype=LP 24;cutoff=2600;level=-3;tune=5;drop=10;droptime=20;decay=90;level=-10" },
      "transient:45,-10,15,0;clipper:3,-1,40,0" },
    { "Verdict", "Snares", "trailer,huge,punchy,roomy", {
        "object=Tin skin;tune=-5;env=Hammer;decay=230;chaos=60;rough=60;punch=80;width=130;level=-4;tune=-8;size=34;decay=420;level=-4",
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;decay=300;ftype=HP 12;cutoff=1200;level=-8",
        "object=War drum;env=Thud;punch=70;tune=-3;decay=220;level=-8" },
      "transient:50,10,20,0;reverb:75,1.8,45,6,0.24" },
    { "Rebar Snare", "Snares", "industrial,metallic,distorted,aggressive", {
        "object=Tin skin;tune=-5;env=Hammer;decay=230;chaos=60;rough=60;punch=80;width=130;level=-4;chaos=80;dirt=Tube;fdrive=35",
        "object=Struck pipe;env=Hammer;ring=1;punch=50;width=130;tune=2;env=Hammer;decay=240;ring=.7;level=-9",
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;decay=170;ftype=HP 12;cutoff=2400;dirt=Fuzz;fdrive=30;level=-12" },
      "drive:55,60,1,-4,0.6;clipper:4,-1,30,-1" },
    { "Snapped Bone", "Snares", "organic,tight,dry,tribal", {
        "object=Bone marimba;env=Hammer;ring=.3;punch=60;tune=3;ring=.25;env=Needle;decay=110;level=-4;force=95",
        "object=Tin skin;tune=-5;env=Hammer;decay=230;chaos=60;rough=60;punch=80;width=130;level=-4;tune=-2;decay=130;level=-7",
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;decay=70;ftype=Band;cutoff=2200;res=20;level=-13" },
      "transient:60,-20,20,0" },
    { "Wire Cage", "Snares", "metal,bright,rattling,aggressive", {
        "object=Tin skin;tune=-5;env=Hammer;decay=230;chaos=60;rough=60;punch=80;width=130;level=-4;tune=-1;chaos=100;rough=90;decay=260",
        "object=Rattling links;env=Needle;ring=.4;low=1500;width=150;tune=0;env=Hammer;decay=220;level=-10",
        "object=War drum;env=Thud;punch=70;tune=2;decay=120;level=-8" },
      "eq:0,-3,500,4;clipper:5,-1,30,-2" },
    { "Gunmetal", "Snares", "trap,tight,punchy,synthetic", {
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;decay=190;ftype=HP 24;cutoff=900;punch=90;level=-5",
        "wave=Basic shapes/Basic Shapes;pos=0;drift=0;keytrack=0;env=Thud;punch=55;ftype=LP 24;cutoff=2600;level=-3;tune=7;drop=16;droptime=18;decay=110;level=-6",
        "object=Tin skin;tune=-5;env=Hammer;decay=230;chaos=60;rough=60;punch=80;width=130;level=-4;tune=5;decay=90;level=-10" },
      "clipper:6,-1,30,-2" },
    { "Collapsed Lung", "Snares", "industrial,crushed,dark,distorted", {
        "object=Tin skin;tune=-5;env=Hammer;decay=230;chaos=60;rough=60;punch=80;width=130;level=-4;tune=-12;size=44;decay=300;dirt=Crush;fdrive=40",
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;decay=260;cutoff=2800;level=-8;dirt=Shred;fdrive=20",
        "object=War drum;env=Thud;punch=70;tune=-7;decay=200;level=-7" },
      "crush:7,9000,45,-2,0.6;punish:40,60,40,-3" },
    { "Sheet Lightning", "Snares", "huge,metallic,bright,chaotic", {
        "object=Thunder sheet;env=Slab drop;width=160;tune=5;size=40;env=Hammer;decay=420;level=-6",
        "object=Tin skin;tune=-5;env=Hammer;decay=230;chaos=60;rough=60;punch=80;width=130;level=-4;decay=240;level=-5",
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;decay=360;ftype=HP 12;cutoff=2600;level=-11" },
      "transient:35,10,0,0;reverb:85,2.6,35,10,0.22" },
    { "Trapdoor", "Snares", "cinematic,deep,falling,distorted", {
        "object=Tin skin;tune=-5;env=Hammer;decay=230;chaos=60;rough=60;punch=80;width=130;level=-4;tune=-5;dirt=Tube;fdrive=30",
        "wave=Basic shapes/Basic Shapes;pos=0;drift=0;keytrack=0;env=Thud;punch=55;ftype=LP 24;cutoff=2600;level=-3;tune=-4;drop=19;droptime=260;decay=620;level=-7",
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;decay=240;ftype=HP 12;cutoff=1600;level=-10" },
      "drive:35,50,1,-3,0.5;reverb:60,1.5,50,5,0.18" },
    { "Paper Soldier", "Snares", "dry,soft,organic,light", {
        "object=Blown skin;exciter=Hammer;tune=5;size=26;env=Thud;decay=150;level=-4",
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;decay=90;ftype=Band;cutoff=3200;res=15;level=-10" },
      "eq:-2,0,900,2" },
    { "Iron Ration", "Snares", "doom,heavy,deep,metallic", {
        "object=Tin skin;tune=-5;env=Hammer;decay=230;chaos=60;rough=60;punch=80;width=130;level=-4;tune=-10;size=52;decay=340;level=-4",
        "object=Struck girder;env=Hammer;ring=1.4;punch=50;tune=0;size=40;env=Hammer;decay=300;ring=.6;level=-10",
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;decay=240;ftype=HP 12;cutoff=900;level=-9" },
      "eq:5,-3,600,2;clipper:4,-1,40,-1" },
    { "Zero Hour", "Snares", "electronic,tight,crushed,mechanical", {
        "wave=Digital/Noise Spectrum Bright;noise=90;env=Needle;decay=120;ftype=HP 12;cutoff=1500;punch=90;level=-5",
        "wave=Basic shapes/Basic Shapes;tune=8;drop=20;droptime=14;env=Click;decay=70;level=-6",
        "object=Struck pipe;env=Hammer;ring=1;punch=50;width=130;tune=12;env=Click;ring=.15;level=-12" },
      "crush:9,14000,10,0,0.5;clipper:4,-1,30,-1" },
    { "Eight Hands", "Claps and sticks", "dry,organic,wide,tight", {
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;ftype=Band;cutoff=1500;res=28;env=Needle;decay=95;width=170;hits=4;gap=11;level=-3",
        "object=Bone marimba;env=Hammer;ring=.3;punch=60;tune=12;size=16;env=Click;ring=.12;hits=4;gap=11;width=170;level=-12" },
      "reverb:35,0.7,40,2,0.16" },
    { "Firing Squad", "Claps and sticks", "aggressive,distorted,punchy,industrial", {
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;env=Needle;decay=140;cutoff=9000;hits=3;gap=17;dirt=Fuzz;fdrive=45;level=-3",
        "object=Tin skin;tune=-5;env=Hammer;decay=230;chaos=60;rough=60;punch=80;width=130;level=-4;tune=3;decay=90;hits=3;gap=17;level=-9" },
      "drive:65,60,2,-5,0.5;clipper:5,-1,30,-2" },
    { "Slow Applause", "Claps and sticks", "roomy,huge,organic,trailer", {
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;ftype=Band;cutoff=1100;res=22;env=Needle;decay=150;width=180;hits=6;gap=16;level=-3",
        "object=War drum;env=Thud;punch=70;tune=2;size=30;decay=80;hits=5;gap=16;level=-10" },
      "reverb:80,1.9,50,10,0.3" },
    { "Knuckle Bones", "Claps and sticks", "dry,organic,tight,light", {
        "object=Bone marimba;env=Hammer;ring=.3;punch=60;tune=10;size=12;env=Click;ring=.12;level=-3;punch=90",
        "object=Bone marimba;env=Hammer;ring=.3;punch=60;tune=17;size=8;env=Click;ring=.08;level=-9" },
      "transient:40,-30,0,0" },
    { "Rim Of Steel", "Claps and sticks", "metallic,tight,bright,industrial", {
        "object=Struck girder;env=Hammer;ring=1.4;punch=50;tune=12;size=20;material=66;env=Click;ring=.25;decay=60;level=-4;punch=90",
        "object=Struck pipe;env=Hammer;ring=1;punch=50;width=130;tune=17;size=10;env=Click;ring=.15;level=-9" },
      "transient:40,-10,10,0" },
    { "Hinge Pin", "Claps and sticks", "mechanical,metallic,dry,tight", {
        "object=Struck pipe;env=Hammer;ring=1;punch=50;width=130;tune=9;size=18;env=Needle;ring=.3;hits=2;gap=24;level=-4",
        "object=Rattling links;env=Needle;ring=.4;low=1500;width=150;tune=12;env=Click;level=-11" },
      "eq:0,-2,600,3" },
    { "Broken Rule", "Claps and sticks", "organic,tight,punchy,dry", {
        "object=Bone marimba;env=Hammer;ring=.3;punch=60;tune=0;size=30;material=36;env=Needle;ring=.2;force=98;level=-3",
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;env=Click;ftype=HP 12;cutoff=3000;level=-14" },
      "transient:50,-20,0,0" },
    { "Static Snap", "Claps and sticks", "synthetic,crushed,tight,electronic", {
        "wave=Digital/Noise Spectrum Bright;noise=80;env=Click;decay=45;ftype=HP 24;cutoff=3000;punch=95;level=-3",
        "wave=Digital/Granular Grit;tune=12;env=Click;level=-10" },
      "crush:8,18000,0,0,0.5" },
    { "Razor", "Hats", "tight,bright,metallic,clean", {
        "wave=Digital/Noise Spectrum Bright;noise=80;env=Click;decay=55;ftype=HP 24;cutoff=6500;width=160;level=-4",
        "object=Tam-tam;tune=34;size=8;env=Needle;decay=60;ring=.4;low=5000;level=-9" },
      "eq:-6,0,900,3" },
    { "Ball Bearings", "Hats", "rattling,metallic,organic,industrial", {
        "object=Rattling links;env=Needle;ring=.4;low=1500;width=150;tune=14;env=Needle;decay=65;ring=.35;low=3500;level=-4",
        "wave=Digital/Noise Spectrum Bright;noise=80;env=Click;decay=55;ftype=HP 24;cutoff=6500;width=160;decay=40;level=-12" },
      "eq:-8,0,900,2" },
    { "Steam Valve", "Hats", "industrial,mechanical,dark,noisy", {
        "wave=Digital/Noise Spectrum Bright;noise=80;env=Click;decay=55;ftype=HP 24;cutoff=6500;width=160;cutoff=4200;ftype=Band;res=18;decay=70;level=-4",
        "object=Struck pipe;env=Hammer;ring=1;punch=50;width=130;tune=29;size=6;env=Click;ring=.15;low=3000;level=-12" },
      "filter:9000,15,0,20" },
    { "Cold Solder", "Hats", "electronic,synthetic,crushed,tight", {
        "wave=Digital/Noise Spectrum Bright;noise=60;tune=24;env=Click;decay=48;ftype=HP 24;cutoff=7500;level=-3",
        "wave=Metal/Cymbal Shimmer Table;tune=17;env=Click;decay=40;ftype=HP 24;cutoff=6000;level=-10" },
      "crush:7,20000,0,0,0.6" },
    { "Broken Glass", "Hats", "bright,organic,glass,light", {
        "object=Glass plate;env=Needle;ring=.5;width=150;tune=31;size=10;env=Needle;decay=60;ring=.35;low=4000;level=-5",
        "wave=Digital/Noise Spectrum Bright;noise=80;env=Click;decay=55;ftype=HP 24;cutoff=6500;width=160;level=-10" },
      "eq:-8,0,900,1" },
    { "Dirty Sleeve", "Hats", "lo-fi,distorted,dark,vintage", {
        "wave=Digital/Noise Spectrum Bright;noise=80;env=Click;decay=55;ftype=HP 24;cutoff=6500;width=160;cutoff=3800;dirt=Fuzz;fdrive=30;decay=75;level=-5",
        "object=Tin skin;tune=24;size=8;env=Click;low=2500;level=-11" },
      "drive:45,40,0,-3,0.6;filter:7000,10,0,0" },
    { "Saw Teeth", "Hats", "metal,aggressive,bright,distorted", {
        "object=Tam-tam;tune=30;size=12;chaos=60;env=Needle;decay=75;ring=.5;low=3500;level=-4;dirt=Tube;fdrive=30",
        "wave=Digital/Noise Spectrum Bright;noise=80;env=Click;decay=55;ftype=HP 24;cutoff=6500;width=160;level=-9" },
      "drive:50,75,4,-5,0.5;clipper:4,-1,20,-2" },
    { "Insect", "Hats", "organic,light,tension,rattling", {
        "object=Bowed cable;exciter=Pick;tune=36;size=6;chaos=90;rough=90;env=Click;decay=50;low=4000;level=-3",
        "object=Rattling links;env=Needle;ring=.4;low=1500;width=150;tune=24;size=8;env=Click;level=-10" },
      "width:160,8,150,0" },
    { "Mountain Skin", "Skins", "cinematic,huge,organic,tribal", {
        "object=War drum;env=Thud;punch=70;tune=-10;size=80;decay=900;level=-2",
        "object=Room-sized membrane;env=Detonation;level=-4;high=900;tune=-10;decay=700;level=-11",
        "object=Bone marimba;env=Hammer;ring=.3;punch=60;tune=-7;env=Click;ring=.12;level=-15" },
      "reverb:75,1.9,55,10,0.22" },
    { "Wet Hide", "Skins", "tribal,organic,dark,roomy", {
        "object=War drum;env=Thud;punch=70;tune=-7;material=16;size=62;decay=420;rough=60;level=-2",
        "object=Blown skin;exciter=Hammer;tune=-7;env=Thud;decay=260;level=-10" },
      "reverb:50,1.1,65,5,0.16" },
    { "Oil Drum", "Skins", "industrial,metallic,distorted,heavy", {
        "object=War drum;env=Thud;punch=70;tune=-8;size=60;decay=420;level=-5",
        "object=Struck girder;env=Hammer;ring=1.4;punch=50;tune=-8;size=66;material=80;env=Hammer;decay=520;ring=.8;body=80;level=-5" },
      "drive:40,55,1,-3,0.6" },
    { "Slack Tom", "Skins", "metal,doom,deep,punchy", {
        "object=War drum;env=Thud;punch=70;tune=-9;size=60;drop=5;droptime=120;decay=480;punch=80;level=-2",
        "wave=Basic shapes/Basic Shapes;pos=0;drift=0;keytrack=0;env=Thud;punch=55;ftype=LP 24;cutoff=2600;level=-3;tune=-9;drop=6;droptime=120;decay=420;level=-9",
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;env=Click;cutoff=4500;level=-16" },
      "transient:40,0,10,0;eq:4,-5,500,3" },
    { "Bone Tom", "Skins", "organic,dry,tight,tribal", {
        "object=Bone marimba;env=Hammer;ring=.3;punch=60;tune=-5;size=60;material=26;ring=.5;env=Hammer;decay=260;level=-3",
        "object=War drum;env=Thud;punch=70;tune=-5;size=44;decay=200;level=-7" },
      "transient:35,-20,0,0" },
    { "Concrete Skin", "Skins", "trailer,punchy,distorted,heavy", {
        "object=War drum;env=Thud;punch=70;tune=-10;size=70;dirt=Tube;fdrive=40;decay=520;level=-3",
        "object=Room-sized membrane;env=Detonation;level=-4;high=900;tune=-13;decay=420;level=-9",
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;env=Needle;cutoff=3000;level=-14" },
      "punish:45,70,50,-3;reverb:70,1.4,50,6,0.16" },
    { "Falling Tom", "Skins", "electronic,synthetic,falling,deep", {
        "wave=Basic shapes/Basic Shapes;pos=0;drift=0;keytrack=0;env=Thud;punch=55;ftype=LP 24;cutoff=2600;level=-3;tune=-9;drop=14;droptime=200;env=Hammer;decay=560;level=-2",
        "object=War drum;env=Thud;punch=70;tune=-7;decay=200;level=-9" },
      "clipper:4,-1,50,-1" },
    { "War Council", "Skins", "cinematic,trailer,ensemble,huge", {
        "object=War drum;env=Thud;punch=70;tune=-10;size=78;decay=800;hits=2;gap=9;width=160;level=-3",
        "object=War drum;env=Thud;punch=70;tune=-9.7;size=72;decay=700;hits=3;gap=13;pan=-35;level=-7",
        "object=War drum;env=Thud;punch=70;tune=-10.4;size=86;decay=900;hits=2;gap=17;pan=35;level=-7" },
      "reverb:90,2.6,50,16,0.26" },
    { "Room Of Heads", "Skins", "huge,deep,dark,roomy", {
        "object=Room-sized membrane;env=Detonation;level=-4;high=900;tune=-12;decay=1500;level=-2",
        "object=War drum;env=Thud;punch=70;tune=-12;decay=500;level=-7" },
      "reverb:95,3.4,60,20,0.24" },
    { "Cable Tom", "Skins", "metallic,resonant,industrial,organic", {
        "object=Bridge cable;tune=-10;env=Hammer;decay=700;ring=1.4;level=-4",
        "object=War drum;env=Thud;punch=70;tune=-8;decay=280;level=-5" },
      "reverb:45,1.0,45,4,0.14" },
    { "Ruined Cymbal", "Cymbals", "metallic,long,dirty,dark", {
        "object=Tam-tam;tune=12;size=40;chaos=60;env=Long ring;decay=4500;ring=9;low=500;level=-3",
        "wave=Metal/Cymbal Shimmer Table;tune=7;env=Slab drop;decay=2200;ftype=HP 12;cutoff=2200;level=-9" },
      "eq:-6,-2,500,1" },
    { "White Flag", "Cymbals", "bright,long,metallic,huge", {
        "wave=Metal/Cymbal Shimmer Table;noise=50;tune=12;env=Long ring;decay=2800;ftype=HP 24;cutoff=3500;width=170;level=-3",
        "object=Tam-tam;tune=19;size=26;env=Long ring;ring=8;low=1200;level=-7" },
      "reverb:80,2.8,35,8,0.18" },
    { "Sheet Of Rain", "Cymbals", "noisy,long,metallic,dark", {
        "object=Thunder sheet;env=Slab drop;width=160;tune=12;size=60;env=Slab drop;decay=3400;ring=8;low=700;level=-3",
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;env=Slab drop;decay=1800;ftype=HP 24;cutoff=5000;level=-12" },
      "filter:9000,5,0,30" },
    { "Saw Blade", "Cymbals", "metallic,ringing,tight,bright", {
        "object=Tam-tam;tune=24;size=18;morph=40;env=Long ring;decay=2600;ring=9;low=1500;level=-3",
        "object=Struck pipe;env=Hammer;ring=1;punch=50;width=130;tune=24;size=8;env=Click;low=2000;level=-13" },
      "eq:-4,0,900,2" },
    { "Dead Bell", "Cymbals", "metallic,ringing,dark,ominous", {
        "object=Cracked bell;tune=7;size=34;env=Long ring;decay=3000;ring=6;level=-3",
        "object=Ice bowls;tune=19;env=Hammer;level=-13" },
      "reverb:70,2.2,50,12,0.18" },
    { "Torn Plate", "Cymbals", "aggressive,metallic,distorted,chaotic", {
        "object=Thunder sheet;env=Slab drop;width=160;tune=16;size=30;chaos=95;env=Slab drop;decay=2400;ring=6;low=900;level=-3;dirt=Tube;fdrive=30",
        "object=Rattling links;env=Needle;ring=.4;low=1500;width=150;tune=14;env=Hammer;decay=500;ring=.8;level=-11" },
      "drive:40,70,4,-4,0.5" },
    { "Small Disaster", "Cymbals", "bright,short,metallic,light", {
        "object=Tam-tam;tune=30;size=10;env=Slab drop;decay=1500;ring=7;low=2500;level=-3",
        "wave=Digital/Noise Spectrum Bright;noise=80;env=Click;decay=55;ftype=HP 24;cutoff=6500;width=160;decay=700;level=-9" },
      "eq:-8,0,900,2" },
    { "Frozen Gong", "Cymbals", "huge,deep,long,ritual", {
        "object=Tam-tam;tune=-7;size=88;env=Long ring;decay=6000;ring=9;level=-3",
        "object=Bowed gong;exciter=Hammer;tune=-12;env=Long ring;decay=5000;level=-10" },
      "reverb:95,4.2,55,20,0.24" },
    { "Anvil Row", "Metal", "metallic,ringing,industrial,bright", {
        "object=Struck girder;env=Hammer;ring=1.4;punch=50;tune=12;size=30;env=Long ring;decay=1200;ring=1.8;level=-4",
        "object=Struck pipe;env=Hammer;ring=1;punch=50;width=130;tune=19;env=Hammer;decay=700;ring=1.2;level=-8" },
      "reverb:55,1.4,40,5,0.16" },
    { "Dropped Chain", "Metal", "rattling,metallic,chaotic,industrial", {
        "object=Anchor chain;env=Hammer;ring=.8;env=Hammer;decay=620;level=-3",
        "object=Rattling links;env=Needle;ring=.4;low=1500;width=150;tune=5;env=Hammer;decay=500;hits=4;gap=38;level=-8" },
      "eq:-3,0,900,2" },
    { "Scaffold Pole", "Metal", "metallic,ringing,resonant,industrial", {
        "object=Struck pipe;env=Hammer;ring=1;punch=50;width=130;tune=0;env=Hammer;decay=1400;ring=4;level=-3",
        "object=Struck pipe;env=Hammer;ring=1;punch=50;width=130;tune=7;size=30;env=Hammer;decay=500;ring=.8;pan=25;level=-10" },
      "reverb:50,1.2,45,4,0.16" },
    { "Bent Girder", "Metal", "heavy,metallic,deep,huge", {
        "object=Struck girder;env=Hammer;ring=1.4;punch=50;tune=-12;size=88;env=Slab drop;decay=1700;ring=2.6;level=-2",
        "object=War drum;env=Thud;punch=70;tune=-10;decay=240;level=-9" },
      "drive:30,50,1,-2,0.5;reverb:80,2.4,50,12,0.18" },
    { "Loose Spring", "Metal", "metallic,rattling,strange,resonant", {
        "object=Garage spring;tune=5;env=Hammer;decay=900;ring=2;level=-3" },
      "delay:4,20,40,60,0.12" },
    { "Shop Floor", "Metal", "industrial,mechanical,tight,metallic", {
        "object=Struck pipe;env=Hammer;ring=1;punch=50;width=130;tune=5;size=28;env=Needle;decay=120;ring=.4;level=-4",
        "object=Struck girder;env=Hammer;ring=1.4;punch=50;tune=0;env=Needle;decay=160;ring=.4;level=-7",
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;env=Click;cutoff=4000;level=-14" },
      "crush:11,18000,10,0,0.4" },
    { "Temple Bowl", "Metal", "ringing,ritual,clean,bright", {
        "object=Ice bowls;tune=12;env=Long ring;decay=3200;ring=5;level=-4",
        "object=Cathedral bell;tune=0;env=Hammer;decay=900;level=-14" },
      "reverb:85,3.5,45,15,0.24" },
    { "Skull Bell", "Metal", "tight,bright,ringing,dry", {
        "object=Cracked bell;tune=14;size=20;env=Hammer;decay=260;ring=.6;level=-3",
        "object=Bone marimba;env=Hammer;ring=.3;punch=60;tune=14;env=Click;level=-14" },
      "eq:-6,0,900,2" },
    { "Submarine Door", "Metal", "deep,metallic,resonant,huge", {
        "object=Struck girder;env=Hammer;ring=1.4;punch=50;tune=-12;size=74;material=80;body=80;env=Slab drop;decay=1900;ring=2.2;level=-3",
        "object=Breathing hull;exciter=Layer;modby=Layer 1;modamt=80;tune=-12;env=Reverb tail;decay=2600;level=-8" },
      "reverb:90,3.0,60,15,0.22" },
    { "Tuned Wreckage", "Metal", "metallic,distorted,chaotic,aggressive", {
        "object=Anchor chain;env=Hammer;ring=.8;tune=-5;env=Hammer;decay=500;level=-4",
        "object=Struck girder;env=Hammer;ring=1.4;punch=50;chaos=70;env=Hammer;decay=600;ring=1;dirt=Tube;fdrive=40;level=-6" },
      "resonator:140,55,60,55,0.3;clipper:4,-1,30,-2" },
    { "Judgement", "Hits", "trailer,huge,deep,heavy", {
        "object=Room-sized membrane;env=Detonation;level=-4;high=900;tune=-14;decay=2200;level=-2",
        "wave=Basic shapes/Basic Shapes;pos=0;drift=0;keytrack=0;env=Thud;punch=55;ftype=LP 24;cutoff=2600;level=-3;tune=-21;drop=16;droptime=160;env=Slab drop;decay=1800;level=-4",
        "object=Struck girder;env=Hammer;ring=1.4;punch=50;tune=-12;env=Slab drop;decay=1200;level=-9",
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;env=Hammer;decay=500;cutoff=3500;level=-11" },
      "transient:35,0,10,0;reverb:95,3.8,50,18,0.26" },
    { "Meteor Shed", "Hits", "trailer,distorted,huge,aggressive", {
        "object=War drum;env=Thud;punch=70;tune=-14;size=88;decay=1000;dirt=Fuzz;fdrive=40;level=-3",
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;env=Slab drop;decay=1300;cutoff=5000;fenv=-60;fenvelope=Sinking;dirt=Shred;fdrive=22;level=-7",
        "wave=Basic shapes/Basic Shapes;pos=0;drift=0;keytrack=0;env=Thud;punch=55;ftype=LP 24;cutoff=2600;level=-3;tune=-20;drop=18;droptime=120;decay=1100;env=Slab drop;level=-4" },
      "drive:45,45,5,-5,0.45;reverb:90,3.2,50,14,0.24" },
    { "Braam Of Rust", "Hits", "trailer,brass,huge,distorted", {
        "wave=Dark/Low Horn Table;pos=30;pathd=50;patht=1;tune=-19;unison=8;detune=26;env=Detonation;attack=18;decay=1500;ftype=LP 24;cutoff=650;fenv=50;fenvelope=Bark;fdrive=70;dirt=Tube;width=150;level=-3",
        "wave=Aggressive/FM Doom;tune=-31;unison=4;env=Detonation;attack=10;decay=1500;cutoff=700;fdrive=60;dirt=Fuzz;level=-8",
        "object=Room-sized membrane;env=Detonation;level=-4;high=900;tune=-12;decay=900;level=-8" },
      "reverb:95,3.6,50,16,0.24" },
    { "Vault Door", "Hits", "cinematic,metallic,heavy,resonant", {
        "object=Struck girder;env=Hammer;ring=1.4;punch=50;tune=-17;size=95;env=Slab drop;decay=1500;ring=2.4;level=-3",
        "object=War drum;env=Thud;punch=70;tune=-12;size=84;decay=500;level=-5",
        "object=Anchor chain;env=Hammer;ring=.8;tune=-3;env=Hammer;decay=520;level=-12" },
      "reverb:90,3.0,55,14,0.24" },
    { "Stomp Of The Many", "Hits", "ensemble,organic,punchy,huge", {
        "object=War drum;env=Thud;punch=70;tune=-12;material=20;size=66;decay=300;hits=4;gap=13;width=170;level=-3",
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;env=Needle;cutoff=1400;hits=5;gap=15;width=180;level=-9",
        "object=Bone marimba;env=Hammer;ring=.3;punch=60;tune=-12;env=Click;hits=4;gap=14;width=170;level=-10" },
      "reverb:80,1.8,55,8,0.22" },
    { "Piano Down A Shaft", "Hits", "cinematic,chaotic,organic,deep", {
        "object=Bridge cable;tune=-14;chaos=80;env=Slab drop;decay=2400;ring=5;level=-4",
        "object=Loose string on steel;tune=-7;env=Hammer;decay=900;level=-9",
        "object=Room-sized membrane;env=Detonation;level=-4;high=900;tune=-12;decay=700;level=-7" },
      "reverb:95,4.0,55,20,0.26" },
    { "Short Fuse", "Hits", "punchy,tight,distorted,aggressive", {
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;env=Hammer;decay=260;cutoff=10000;fenv=-40;fenvelope=Sinking;punch=95;dirt=Shred;fdrive=28;level=-4",
        "object=War drum;env=Thud;punch=70;tune=-7;decay=260;dirt=Fuzz;fdrive=40;level=-5" },
      "clipper:8,-1,25,-3" },
    { "Heart Of The Mine", "Hits", "deep,dark,ominous,soft", {
        "object=Room-sized membrane;env=Detonation;level=-4;high=900;tune=-17;decay=1300;force=50;high=420;level=-2",
        "wave=Basic shapes/Basic Shapes;pos=0;drift=0;keytrack=0;env=Thud;punch=55;ftype=LP 24;cutoff=2600;level=-3;tune=-22;drop=4;env=Slab drop;decay=900;level=-6" },
      "reverb:95,4.4,75,20,0.26" },
    { "Backwards Breath", "Effects", "transition,swell,dark,organic", {
        "object=Breathing hull;tune=-7;env=Reverse;attack=1100;level=-3;width=160",
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;env=Reverse;attack=1100;cutoff=900;fenv=60;fenvelope=Curtain;level=-9" },
      "reverb:80,2.5,55,0,0.2" },
    { "Reverse Gong", "Effects", "transition,swell,metallic,huge", {
        "object=Bowed gong;tune=-5;env=Reverse;attack=1400;force=80;level=-3",
        "wave=Metal/Tam Tam Swell;env=Reverse;attack=1400;level=-8" },
      "reverb:90,3.0,50,0,0.2" },
    { "Pressure Riser", "Effects", "riser,tension,synthetic,distorted", {
        "wave=Aggressive/FM Feedback Saw;pos=30;unison=5;tune=-12;drop=-14;droptime=3400;env=Reverse;attack=2000;cutoff=900;fenv=60;fenvelope=Curtain;dirt=Tube;fdrive=40;level=-5",
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;env=Reverse;attack=2000;cutoff=1500;level=-8" },
      "reverb:70,2.0,50,0,0.16" },
    { "Fuse Box", "Effects", "glitch,electronic,crushed,mechanical", {
        "wave=Digital/Granular Grit;tune=7;env=Needle;decay=70;hits=5;gap=26;level=-3",
        "wave=Digital/PD Saw Pulse;tune=19;drop=30;droptime=30;env=Click;hits=3;gap=44;level=-9" },
      "crush:5,9000,30,0,0.8;delay:2,30,50,90,0.2" },
    { "Sub Drop", "Effects", "trailer,deep,falling,sustained", {
        "wave=Basic shapes/Basic Shapes;pos=0;drift=0;keytrack=0;env=Thud;punch=55;ftype=LP 24;cutoff=2600;level=-3;tune=-22;drop=17;droptime=1500;env=Slab drop;decay=2600;level=-2;dirt=Warm;fdrive=25" },
      "clipper:3,-1,60,-1" },
    { "Ratchet Teeth", "Effects", "mechanical,metallic,tight,industrial", {
        "object=Struck pipe;env=Hammer;ring=1;punch=50;width=130;tune=19;size=8;env=Click;ring=.12;hits=8;gap=21;level=-3",
        "object=Rattling links;env=Needle;ring=.4;low=1500;width=150;tune=12;env=Click;hits=8;gap=21;level=-9" },
      "eq:-6,0,900,2" },
    { "Fingernails", "Effects", "tension,organic,strange,rough", {
        "object=Bowed cable;tune=12;size=14;rough=100;chaos=80;env=Stab;attack=20;sustain=0;decay=420;level=-3;width=150",
        "object=Bowed spring;tune=19;rough=90;chaos=80;env=Stab;attack=40;sustain=0;decay=500;level=-10" },
      "reverb:60,1.6,50,6,0.18" },
    { "Shaken Bones", "Effects", "organic,tribal,rattling,light", {
        "object=Rattling links;env=Needle;ring=.4;low=1500;width=150;material=30;tune=7;env=Needle;decay=90;hits=3;gap=32;level=-3",
        "object=Bone marimba;env=Hammer;ring=.3;punch=60;tune=14;size=10;env=Click;hits=3;gap=32;width=160;level=-9" },
      "reverb:40,0.8,50,3,0.12" },
    { "Gas Leak", "Effects", "noisy,industrial,dark,mechanical", {
        "wave=Digital/Noise Spectrum Dark;noise=90;env=Hammer;cutoff=6000;width=150;punch=60;env=Stab;attack=6;sustain=0;decay=380;ftype=Band;cutoff=3800;res=35;width=170;level=-3" },
      "filter:6000,30,1,40" },
    { "Screaming Hinge", "Effects", "aggressive,metallic,strange,tension", {
        "object=Bowed girder;tune=7;size=40;rough=100;chaos=90;force=90;env=Stab;attack=8;sustain=0;decay=620;dirt=Scream;fdrive=20;level=-3" },
      "drive:45,60,1,-4,0.5" },
    };
    return d;
}

const std::vector<ModelledKit>& modelledKits()
{
    static const std::vector<ModelledKit> k {
    { "Room Tone Zero", "Industrial", "Struck pipe, sheet steel and something under the floor. Nothing here is a recording.",
      "g=Industrial,Game Score;m=Dark,Mechanical;c=Metallic,Punchy,Tight;x=Strong", "Punish Bus", 20,
      "Night Shift,Rebar Snare,Rim Of Steel,Firing Squad,Steam Valve,-,-,Oil Drum@4,Oil Drum@0,Oil Drum@-5,Ruined Cymbal,Saw Blade,Skull Bell,Torn Plate,Small Disaster,Anvil Row" },
    { "Buried Alive", "Brutal Hybrid", "Everything through a wall, then the wall as well.",
      "g=Industrial,Metal,Game Score;m=Aggressive,Dark;c=Distorted,Deep,Punchy;x=Extreme", "Industrial Crush", 35,
      "Buried Generator,Collapsed Lung,Hinge Pin,Firing Squad,Saw Teeth,-,-,Concrete Skin@5,Concrete Skin@0,Concrete Skin@-5,Torn Plate,Shop Floor,Skull Bell,Tuned Wreckage,Short Fuse,Fuse Box" },
    { "Giants At Work", "Trailer Ensemble", "Eight players, four tonnes, one downbeat.",
      "g=Trailer,Cinematic,Orchestral;m=Epic,Driving;c=Huge,Organic,Deep;x=Heavy", "Trailer Glue", 15,
      "Slab,Verdict,Broken Rule,Stomp Of The Many,Ball Bearings,-,-,War Council@5,War Council@0,War Council@-5,Judgement,Bent Girder,Frozen Gong,Reverse Gong,Pressure Riser,Sub Drop" },
    { "Sand And Bone", "Ritual & Tribal", "Hide, bone and a long walk home.",
      "g=Tribal,Cinematic;m=Ritual,Dark;c=Organic,Roomy,Huge;x=Moderate", "Analog Chain", 8,
      "Ribcage,Snapped Bone,Knuckle Bones,Eight Hands,Insect,-,-,Wet Hide@7,Wet Hide@2,Mountain Skin@-3,Frozen Gong,Temple Bowl,Skull Bell,Dropped Chain,Shaken Bones,Bone Tom" },
    { "Hell's Assembly Line", "Brutal Hybrid", "It makes something. Best not to ask what.",
      "g=Industrial,Metal,Game Score;m=Aggressive,Mechanical;c=Metallic,Distorted,Crushed;x=Extreme", "Punish Bus", 40,
      "Hydraulic Kick,Wire Cage,Shop Floor,Firing Squad,Saw Teeth,-,-,Oil Drum@5,Oil Drum@0,Bent Girder@0,Torn Plate,Saw Blade,Anvil Row,Tuned Wreckage,Screaming Hinge,Ratchet Teeth" },
    { "Drowned City", "Cinematic", "Impacts heard from under forty metres of water.",
      "g=Cinematic,Game Score;m=Ominous,Melancholic;c=Deep,Huge,Wide;x=Moderate", "Huge Hall", 5,
      "Heart Of The Mine,Trapdoor,Hinge Pin,Slow Applause,Broken Glass,-,-,Room Of Heads@7,Room Of Heads@2,Room Of Heads@-3,Frozen Gong,Dead Bell,Temple Bowl,Submarine Door,Backwards Breath,Sub Drop" },
    { "Doom Mass", "Doom & Metal", "Slow enough to count the bodies.",
      "g=Doom,Metal;m=Ominous,Dark;c=Deep,Distorted,Huge;x=Heavy", "Doom Weight", 25,
      "Doom Furnace,Iron Ration,Broken Rule,Slow Applause,Dirty Sleeve,-,-,Slack Tom@5,Slack Tom@0,Slack Tom@-6,Ruined Cymbal,Saw Blade,Dead Bell,Torn Plate,Small Disaster,Judgement" },
    { "Meat Locker", "Industrial", "Cold, wet, close and hanging.",
      "g=Industrial,Lo-fi;m=Dark,Ominous;c=Dirty,Organic,Tight;x=Strong", "Lo-fi Bunker", 15,
      "Fist,Paper Soldier,Knuckle Bones,Eight Hands,Dirty Sleeve,-,-,Bone Tom@5,Bone Tom@0,Bone Tom@-6,Ruined Cymbal,Loose Spring,Skull Bell,Dropped Chain,Gas Leak,Fingernails" },
    { "Neon Autopsy", "Hybrid Trap", "Eight-o-eights with the skin off.",
      "g=Trap,Electronic,Game Score;m=Tense,Dark;c=Deep,Synthetic,Crushed;x=Heavy", "Analog Chain", 10,
      "Growling Eight,Gunmetal,Static Snap,Firing Squad,Cold Solder,-,-,Falling Tom@7,Falling Tom@0,Falling Tom@-5,White Flag,Saw Blade,Skull Bell,Fuse Box,Backwards Breath,Undertow Eight" },
    { "Undertow", "Hybrid Trap", "A long low pull and very little on top.",
      "g=Trap,Electronic;m=Dark,Ominous;c=Deep,Synthetic,Tight;x=Moderate", "Tape Warmth", 0,
      "Undertow Eight,Zero Hour,Rim Of Steel,Eight Hands,Razor,-,-,Falling Tom@5,Falling Tom@0,Falling Tom@-7,White Flag,Small Disaster,Temple Bowl,Reverse Gong,Pressure Riser,Sub Drop" },
    { "Iron Choir", "Trailer Ensemble", "Metal, massed, and in no hurry.",
      "g=Trailer,Cinematic,Industrial;m=Epic,Ominous;c=Metallic,Huge,Deep;x=Heavy", "Huge Hall", 12,
      "Blast Door,Sheet Lightning,Rim Of Steel,Stomp Of The Many,Ball Bearings,-,-,Bent Girder@7,Bent Girder@2,Bent Girder@-5,Vault Door,Anvil Row,Dead Bell,Submarine Door,Braam Of Rust,Frozen Gong" },
    { "Rust Clock", "Hybrid", "Small parts, all of them late.",
      "g=Game Score,Electronic,Industrial;m=Tense,Mechanical;c=Tight,Metallic,Clean;x=Moderate", "Analog Chain", 5,
      "Piston One,Tin Tooth,Hinge Pin,Eight Hands,Steam Valve,-,-,Cable Tom@7,Cable Tom@0,Cable Tom@-5,Saw Blade,Shop Floor,Skull Bell,Loose Spring,Ratchet Teeth,Scaffold Pole" },
    { "Black Site", "Industrial", "No windows. One drain.",
      "g=Industrial,Game Score,Cinematic;m=Tense,Dark;c=Punchy,Metallic,Dirty;x=Strong", "Dark Room", 18,
      "Night Shift,Collapsed Lung,Broken Rule,Firing Squad,Steam Valve,-,-,Concrete Skin@6,Oil Drum@0,Concrete Skin@-6,Vault Door,Shop Floor,Scaffold Pole,Screaming Hinge,Gas Leak,Dropped Chain" },
    { "Teeth", "Brutal Hybrid", "Short, sharp, and it does not let go.",
      "g=Metal,Game Score,Industrial;m=Aggressive,Driving;c=Tight,Punchy,Distorted;x=Extreme", "Metal Bus", 30,
      "Fist,Wire Cage,Rim Of Steel,Firing Squad,Saw Teeth,-,-,Slack Tom@7,Slack Tom@2,Slack Tom@-4,Torn Plate,Saw Blade,Skull Bell,Sheet Of Rain,Short Fuse,Anvil Row" },
    { "Funeral For A Machine", "Doom & Metal", "It ran for ninety years.",
      "g=Doom,Industrial;m=Melancholic,Ominous;c=Deep,Metallic,Roomy;x=Heavy", "Doom Weight", 15,
      "Doom Furnace,Rebar Snare,Shop Floor,Slow Applause,Dirty Sleeve,-,-,Oil Drum@3,Oil Drum@-2,Room Of Heads@0,Ruined Cymbal,Dead Bell,Temple Bowl,Submarine Door,Backwards Breath,Heart Of The Mine" },
    { "Spice Harvest", "Ritual & Tribal", "Deep desert, deeper drums.",
      "g=Tribal,Cinematic,Trailer;m=Epic,Ritual;c=Huge,Deep,Organic;x=Strong", "Trailer Glue", 10,
      "Slab,Snapped Bone,Broken Rule,Stomp Of The Many,Insect,-,-,Mountain Skin@7,Mountain Skin@2,Mountain Skin@-4,Frozen Gong,Temple Bowl,Dead Bell,Reverse Gong,Shaken Bones,Judgement" },
    { "Low Orbit", "Cinematic", "Weightless, until the hit.",
      "g=Cinematic,Electronic,Game Score;m=Tense,Ominous;c=Wide,Synthetic,Deep;x=Moderate", "Huge Hall", 0,
      "Glass Jaw,Zero Hour,Static Snap,Slow Applause,Cold Solder,-,-,Falling Tom@7,Falling Tom@2,Falling Tom@-3,White Flag,Temple Bowl,Skull Bell,Reverse Gong,Pressure Riser,Sub Drop" },
    { "Siege Weather", "Trailer Ensemble", "Thunder, with a plan.",
      "g=Trailer,Game Score,Cinematic;m=Epic,Aggressive;c=Huge,Punchy,Distorted;x=Extreme", "Trailer Glue", 28,
      "Blast Door,Verdict,Broken Rule,Stomp Of The Many,Ball Bearings,-,-,Concrete Skin@5,War Council@0,War Council@-5,Meteor Shed,Vault Door,Frozen Gong,Sheet Of Rain,Pressure Riser,Braam Of Rust" },
    { "Glass Factory Fire", "Hybrid", "Bright things breaking in the dark.",
      "g=Industrial,Electronic;m=Chaotic,Tense;c=Metallic,Wide,Crushed;x=Strong", "Smashed", 15,
      "Piston One,Sheet Lightning,Rim Of Steel,Static Snap,Broken Glass,-,-,Cable Tom@8,Cable Tom@3,Oil Drum@-2,Torn Plate,Temple Bowl,Dead Bell,Tuned Wreckage,Fuse Box,Short Fuse" },
    { "The Long Corridor", "Cinematic", "One hit, then the building thinks about it.",
      "g=Cinematic,Game Score;m=Ominous,Tense;c=Roomy,Deep,Organic;x=Soft", "Dark Room", 0,
      "Heart Of The Mine,Paper Soldier,Knuckle Bones,Eight Hands,Insect,-,-,Wet Hide@5,Wet Hide@0,Room Of Heads@-2,Dead Bell,Loose Spring,Temple Bowl,Backwards Breath,Fingernails,Piano Down A Shaft" },
    { "Riot Shield", "Industrial", "Boots, batons, corrugated iron.",
      "g=Industrial,Game Score,Trap;m=Aggressive,Chaotic;c=Punchy,Metallic,Dirty;x=Heavy", "Industrial Crush", 25,
      "Hydraulic Kick,Rebar Snare,Broken Rule,Firing Squad,Ball Bearings,-,-,Oil Drum@7,Oil Drum@2,Concrete Skin@-3,Sheet Of Rain,Scaffold Pole,Anvil Row,Dropped Chain,Short Fuse,Shop Floor" },
    { "Katana Rain", "Metal", "Fast hands and thin plates.",
      "g=Metal;m=Aggressive,Driving;c=Tight,Metallic,Punchy;x=Heavy", "Metal Bus", 15,
      "Fist,Tin Tooth,Rim Of Steel,Eight Hands,Razor,-,-,Slack Tom@8,Slack Tom@3,Slack Tom@-3,White Flag,Saw Blade,Skull Bell,Torn Plate,Small Disaster,Anvil Row" },
    { "Copper Veins", "Electronic & Synth", "Current with a pulse.",
      "g=Electronic,Game Score;m=Mechanical,Driving;c=Synthetic,Tight,Clean;x=Moderate", "Tape Warmth", 0,
      "Glass Jaw,Zero Hour,Static Snap,Eight Hands,Cold Solder,-,-,Falling Tom@9,Falling Tom@4,Falling Tom@-1,Small Disaster,Saw Blade,Skull Bell,Fuse Box,Ratchet Teeth,Loose Spring" },
    { "Cathedral Collapse", "Trailer Ensemble", "The roof, then the bells, then the organ.",
      "g=Trailer,Cinematic,Orchestral;m=Epic,Chaotic;c=Huge,Metallic,Distorted;x=Extreme", "Huge Hall", 22,
      "Blast Door,Sheet Lightning,Broken Rule,Slow Applause,Ball Bearings,-,-,War Council@6,War Council@1,Room Of Heads@-2,Meteor Shed,Dead Bell,Frozen Gong,Piano Down A Shaft,Reverse Gong,Braam Of Rust" },
    { "Workhouse", "Rock", "A real kit's shape, built from the wrong things.",
      "g=Rock,Industrial,Indie;m=Driving,Dark;c=Organic,Punchy,Roomy;x=Moderate", "Rock Room", 8,
      "Fist,Tin Tooth,Knuckle Bones,Eight Hands,Dirty Sleeve,-,-,Bone Tom@7,Slack Tom@1,Slack Tom@-5,Ruined Cymbal,Saw Blade,Skull Bell,Sheet Of Rain,Small Disaster,Scaffold Pole" },
    };
    return k;
}

int findDrum (const juce::String& name) { for (int i = 0; i < (int) drums().size(); ++i) if (name.equalsIgnoreCase (drums()[(size_t) i].name)) return i; return -1; }
juce::StringArray drumGroups() { juce::StringArray g; for (auto& d : drums()) g.addIfNotAlreadyThere (d.group); return g; }

/** The hats' other two: the pedal shuts sooner, the open pair rings on. */
static juce::String hatLayer (const juce::String& text, int which)
{
    Live l (text); using L = rig::LayerBlock;
    if (which == 1) { l.block.set (L::pADec, l.block.getBase (L::pADec) * 0.55f); l.block.set (L::pVLevel, l.block.getBase (L::pVLevel) - 2.0f); }
    if (which == 2) { l.block.set (L::pADec, juce::jmax (420.0f, l.block.getBase (L::pADec) * 9.0f)); l.block.set (L::pRing, juce::jmax (1.6f, l.block.getBase (L::pRing) * 8.0f)); }
    return l.write();
}

DesignedKit::Pad drumPad (int index, float tune, int pad)
{
    DesignedKit::Pad p;
    if (! juce::isPositiveAndBelow (index, (int) drums().size())) return p;
    const auto& d = drums()[(size_t) index];
    const bool hats = juce::String (d.group) == "Hats";
    p.label = d.name; p.tune = tune; p.level = true;
    if (hats && pad == 5) p.label << " shut"; if (hats && pad == 6) p.label << " open";
    float trim = 0; for (auto& t : drumTrims) if (juce::String (t.name) == d.name) trim = t.db;
    for (auto* l : d.layers) { DesignedKit::Layer x; x.source = hats && (pad == 5 || pad == 6) ? hatLayer (l, pad - 4) : "live:" + juce::String (l); x.gainDb = juce::jmin (12.0f, trim); p.layers.push_back (x); }
    for (auto& one : juce::StringArray::fromTokens (d.fx, ";", ""))
    {
        if (one.trim().isEmpty()) continue;
        const auto v = juce::StringArray::fromTokens (one.fromFirstOccurrenceOf (":", false, false), ",", "");
        DesignedKit::FxDef f; f.type = Fx::typeFromName (one.upToFirstOccurrenceOf (":", false, false));
        for (int i = 0; i < Fx::numKnobs; ++i) f.k[i] = i < v.size() ? v[i].getFloatValue() : Fx::knobs (f.type)[(size_t) i].def;
        f.mix = v.size() > 4 ? v[4].getFloatValue() : 1.0f;
        p.fx.push_back (f);
    }
    p.volDb = drumLevel (d.group) + juce::jmax (0.0f, trim - 12.0f);
    return p;
}

/** Cymbals, hats and effects sit a little under the rest. */
float drumLevel (const juce::String& g)
{
    return g == "Kicks" ? 0.0f : g == "Hats" ? -9.0f : g == "Cymbals" ? -7.0f : g == "Effects" ? -6.0f : g == "Metal" ? -5.0f : g == "Claps and sticks" ? -4.0f : g == "Hits" ? 0.0f : -2.0f;
}

DesignedKit modelledKit (const ModelledKit& k)
{
    DesignedKit d; d.name = k.name; d.category = k.category; d.blurb = k.blurb; d.masterChain = k.chain; d.punish = k.punish; d.volumeDb = -3;
    for (auto& t : kitTrims) if (juce::String (t.name) == k.name) d.volumeDb = t.db;
    const auto t = juce::StringArray::fromTokens (k.drums, ",", "");
    juce::String last;
    for (int i = 0; i < 16; ++i)
    {
        auto one = t[i].trim(); if (one == "-") one = last; else last = one;
        d.pads[(size_t) i] = drumPad (findDrum (one.upToFirstOccurrenceOf ("@", false, false)), one.fromFirstOccurrenceOf ("@", false, false).getFloatValue(), i);
    }
    return d;
}

std::vector<int> drumsForPad (int pad)
{
    static const char* const groups[16] { "Kicks,Hits", "Snares", "Claps and sticks", "Claps and sticks,Snares", "Hats", "Hats", "Hats", "Skins", "Skins", "Skins,Hits", "Cymbals,Hits", "Cymbals,Metal", "Metal,Cymbals", "Metal,Cymbals", "Effects,Hits", "Effects,Metal" };
    const auto g = juce::StringArray::fromTokens (groups[(size_t) juce::jlimit (0, 15, pad)], ",", "");
    std::vector<int> out; for (int i = 0; i < (int) drums().size(); ++i) if (g.contains (drums()[(size_t) i].group)) out.push_back (i);
    return out;
}
} // namespace ts::kit
