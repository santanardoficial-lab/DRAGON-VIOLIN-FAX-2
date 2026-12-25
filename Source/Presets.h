#pragma once
struct Preset { const char* name;
  float att, dec, sus, rel,      // envolvente (s, s, 0-1, s)
        cut, res, hp,            // filtro
        drive, rev, room, delay, chorus,
        trem, tremHz, vib,       // vibrato en semitonos
        detune, low, high,       // unisono (cents), octava abajo / arriba
        rise, riseT,             // barrido de tono (semitonos, s)
        reverse, glide, noise, cello; };
static const Preset presets[24] = {
//  nombre                 att   dec   sus  rel  cut    res  hp   drv  rev  room dly  cho  trem hz  vib  det low  high rise riseT rv gl   noise cello
{"Dark Hip Hop Violin",   .02f, .8f,  .7f, .35f, 2200, .9f,  90, .25f,.22f,.5f, .15f,.1f, 0,  0,  .05f, 6, .25f, 0,    0, 0,   0, 0,    0,   0},
{"Trap Violin",           .003f,.35f, .35f,.18f, 7000, 1.1f,220, .2f, .18f,.4f, .3f, 0,   0,  0,  0,    9, 0,   .2f,  0, 0,   0, 0,    0,   0},
{"Aggressive Violin",     .002f,.5f,  .8f, .15f, 9000, 1.8f,180, .75f,.12f,.3f, 0,   0,   0,  0,  .08f,14, .3f, 0,  -.7f, .05f,0, 0,    .02f,0},
{"Street Violin",         .03f, 1,    .75f,.25f, 3800, .8f, 350, .4f, .08f,.2f, .1f, 0,   0,  0,  .15f, 0, 0,   0,    0, 0,   0, 0,    .01f,0},
{"Emotional Violin",      .18f, 1.5f, .85f,.9f,  6000, .7f, 120, .0f, .4f, .75f,.12f,.1f, 0,  0,  .25f, 4, 0,   0,    0, 0,   0, .08f, 0,   0},
{"Drill Violin",          .005f,.6f,  .6f, .2f,  4500, 1.4f,150, .35f,.15f,.4f, .28f,0,   0,  0,  .06f, 7, .2f, 0,   -2,  .12f,0, .14f, 0,   0},
{"Epic Cinema Strings",   .12f, 2,    .95f,1.4f, 11000,.7f,  50, .08f,.45f,.85f,0,   .25f,0,  0,  .06f,12, .6f, .25f, 0, 0,   0, 0,    0,   1},
{"Dark Orchestra",        .35f, 2,    .9f, 1.8f, 1400, .7f,  35, .15f,.5f, .9f, 0,   .15f,0,  0,  .04f,10, .8f, 0,    0, 0,   0, 0,    0,   1},
{"Horror Strings",        .2f,  2,    .9f, 1.2f, 8000, 2.5f,200, .2f, .45f,.8f, .1f, 0,  .35f,11, .5f, 55, 0,   .3f,  0, 0,   0, 0,    .03f,0},
{"Suspense Violin",       .05f, 1,    .9f, .6f,  5000, 1.2f,250, .05f,.35f,.7f, .2f, 0,  .85f,8.5f,0,   8, 0,   0,   .5f, 4,  0, 0,    0,   0},
{"Epic Legato",           .14f, 1,    1,   .8f,  9500, .7f,  80, .05f,.35f,.7f, .1f, .2f, 0,  0,  .2f,  7, .35f,0,    0, 0,   0, .18f, 0,   1},
{"Cinematic Ensemble",    .08f, 1.5f, .9f, 1,    13000,.7f,  60, 0,   .3f, .65f,0,   .6f, 0,  0,  .08f,18, .45f,.35f, 0, 0,   0, 0,    0,   1},
{"Chetra Soft",           .015f,.9f,  0,   .5f,  3200, .7f, 120, 0,   .28f,.55f,.12f,.1f, 0,  0,  0,    8, .3f, 0,    0, 0,   0, 0,    0,   1},
{"Chetra Attack",         .001f,.4f,  0,   .18f, 10000,1.3f,160, .45f,.2f, .45f,0,   0,   0,  0,  0,   12, .5f, .3f,.8f, .04f,0, 0,    .04f,1},
{"Indian String",         .04f, 1.2f, .7f, .5f,  4200, 3,   300, .25f,.3f, .6f, .25f,.35f,0,  0,  .45f, 5, .3f, 0,   -1.5f,.2f,0, .12f,0,   0},
{"Ethnic Violin",         .025f,.9f,  .75f,.35f, 3000, 3.5f,450, .3f, .2f, .45f,.1f, 0,   0,  0,  .35f, 0, 0,   0,    1, .09f,0, .07f, .015f,0},
{"Hybrid Strings",        .06f, 1,    .8f, .8f,  7500, 1.6f, 70, .55f,.3f, .6f, .2f, .5f,.6f, 6,  .05f,22, .55f,.2f,  0, 0,   0, 0,    0,   0},
{"Oriental Strings",      .07f, 1.4f, .8f, .7f,  5500, 2,   220, .1f, .35f,.7f, .35f,.45f,.25f,5, .4f, 15, 0,   .35f,-.5f,.3f, 0, .1f,  0,   0},
{"Dragon Impact",         .001f,1.8f, 0,   1.5f, 3500, 1.2f, 30, .85f,.55f,.95f,0,   .2f, 0,  0,  0,   30, 1,   0,    7, .25f,0, 0,    .25f,1},
{"Reverse Violin",        .3f,  1,    1,   .4f,  8000, .8f, 100, .05f,.35f,.7f, .2f, .2f, 0,  0,  0,    6, 0,   0,    0, 0,   1, 0,    0,   0},
{"Horror Screams",        .02f, 1,    .9f, .7f,  12000,5,   900, .6f, .5f, .85f,.3f, 0,  .4f, 14, 1.2f,70, 0,   .7f, -5, 1.2f,0, 0,    .12f,0},
{"Dragon Atmosphere",     1.2f, 3,    1,   3.5f, 1800, 1.5f, 40, .1f, .75f,1,   .35f,.6f,.2f,.3f,.1f, 25, .8f, .3f,  0, 0,   0, 0,    .08f,1},
{"Cinematic Rise",        1.5f, 2,    1,   1.2f, 9000, 1.4f, 80, .25f,.5f, .85f,.15f,.3f,.5f, 9,  .1f, 20, .3f, .3f,-12,  5,  0, 0,    .1f, 1},
{"Dark Transition",       .6f,  3,    .8f, 2,    1100, 2.5f, 30, .4f, .65f,.95f,.3f, .2f, 0,  0,  .1f, 20, .7f, 0,   12,  3,  1, 0,    .15f,1},
};
