// Twilight's Fall card-type icons (0.89.x drafts, owner 2026-11-26: "We are cleared to using the backings of all the cards
// that identify the type of card"): outlines traced / rebuilt from the Twilight's Fall rulebook's card backs
// (docs/owner/tf/te_twilights_fall_rulebook_web.pdf pp. 8-10; outlines kept in docs/owner/tf/tf_card_icons.json). -1..1, y down;
// a contour with hole = true is cut out of the ones before it (even-odd).
struct IconContour { bool hole; int n; const float* xy; };
struct IconDef { int n; const IconContour* contours; };
const float kIcon_ability_0[] = {1.000f, 0.000f, 0.978f, 0.005f, 0.915f, 0.031f, 0.816f, 0.085f, 0.692f, 0.169f, 0.552f, 0.280f, 0.411f, 0.411f, 0.280f, 0.552f, 0.169f, 0.692f, 0.085f, 0.816f, 0.031f, 0.915f, 0.005f, 0.978f, 0.000f, 1.000f, -0.005f, 0.978f, -0.031f, 0.915f, -0.085f, 0.816f, -0.169f, 0.692f, -0.280f, 0.552f, -0.411f, 0.411f, -0.552f, 0.280f, -0.692f, 0.169f, -0.816f, 0.085f, -0.915f, 0.031f, -0.978f, 0.005f, -1.000f, 0.000f, -0.978f, -0.005f, -0.915f, -0.031f, -0.816f, -0.085f, -0.692f, -0.169f, -0.552f, -0.280f, -0.411f, -0.411f, -0.280f, -0.552f, -0.169f, -0.692f, -0.085f, -0.816f, -0.031f, -0.915f, -0.005f, -0.978f, -0.000f, -1.000f, 0.005f, -0.978f, 0.031f, -0.915f, 0.085f, -0.816f, 0.169f, -0.692f, 0.280f, -0.552f, 0.411f, -0.411f, 0.552f, -0.280f, 0.692f, -0.169f, 0.816f, -0.085f, 0.915f, -0.031f, 0.978f, -0.005f};
const float kIcon_ability_1[] = {0.000f, -0.330f, 0.330f, 0.000f, 0.000f, 0.330f, -0.330f, 0.000f};
const IconContour kIcon_ability[] = {{false, 48, kIcon_ability_0}, {true, 4, kIcon_ability_1}};
const float kIcon_upgrade_0[] = {0.000f, -0.820f, 0.125f, -0.640f, 0.223f, -0.400f, 0.300f, -0.120f, 0.320f, 0.060f, 0.195f, 0.180f, 0.195f, 0.380f, 0.404f, 0.520f, 0.418f, 0.760f, 0.181f, 0.780f, 0.125f, 0.800f, 0.070f, 0.950f, -0.070f, 0.950f, -0.125f, 0.800f, -0.181f, 0.780f, -0.418f, 0.760f, -0.404f, 0.520f, -0.195f, 0.380f, -0.195f, 0.180f, -0.320f, 0.060f, -0.300f, -0.120f, -0.223f, -0.400f, -0.125f, -0.640f, 0.000f, -0.820f};
const float kIcon_upgrade_1[] = {-0.063f, -0.460f, 0.063f, -0.460f, 0.063f, -0.100f, -0.063f, -0.100f};
const float kIcon_upgrade_2[] = {-0.063f, 0.100f, 0.063f, 0.100f, 0.063f, 0.440f, 0.173f, 0.510f, 0.168f, 0.670f, -0.168f, 0.670f, -0.173f, 0.510f, -0.063f, 0.440f};
const IconContour kIcon_upgrade[] = {{false, 24, kIcon_upgrade_0}, {true, 4, kIcon_upgrade_1}, {true, 8, kIcon_upgrade_2}};
const float kIcon_genome_0[] = {-0.591f, -0.430f, -0.611f, 0.081f, -0.441f, 0.280f, -0.439f, 0.536f, 0.033f, 1.000f, 0.045f, -0.211f, -0.055f, -0.334f, -0.063f, -0.467f, -0.146f, -0.425f, -0.208f, -0.344f, -0.227f, -0.076f};
const float kIcon_genome_1[] = {-0.048f, -0.057f, -0.038f, 0.430f, -0.205f, 0.595f, -0.227f, 0.103f};
const float kIcon_genome_2[] = {-0.028f, -1.000f, -0.041f, -0.558f, 0.244f, -0.233f, 0.244f, 0.378f, 0.343f, 0.484f, 0.365f, 0.722f, 0.601f, 0.491f, 0.603f, -0.123f, 0.576f, -0.165f, 0.453f, -0.049f, 0.441f, 0.174f, 0.343f, 0.263f, 0.335f, -0.115f, 0.431f, -0.101f, 0.429f, -0.541f};
const IconContour kIcon_genome[] = {{false, 11, kIcon_genome_0}, {true, 4, kIcon_genome_1}, {false, 15, kIcon_genome_2}};
const float kIcon_paradigm_0[] = {-0.633f, 0.252f, -0.683f, 0.291f, -0.683f, 0.543f, -0.544f, 0.676f, -0.514f, 0.643f, -0.514f, 0.352f};
const float kIcon_paradigm_1[] = {-0.087f, 0.078f, -0.226f, 0.183f, -0.229f, 0.609f, -0.190f, 0.676f, -0.143f, 0.670f, -0.060f, 0.562f, -0.057f, 0.136f};
const float kIcon_paradigm_2[] = {0.453f, 0.019f, 0.398f, 0.083f, 0.425f, 0.294f, 0.494f, 0.238f, 0.486f, 0.053f};
const float kIcon_paradigm_3[] = {-0.007f, -0.421f, -0.032f, -0.299f, 0.084f, -0.155f, 0.082f, 1.000f, 0.325f, 1.000f, 0.381f, 0.922f, 0.389f, 0.670f, 0.270f, 0.524f, 0.265f, -0.180f, 0.090f, -0.374f};
const float kIcon_paradigm_4[] = {0.539f, -0.540f, 0.500f, -0.454f, 0.503f, -0.102f, 0.572f, -0.064f, 0.675f, -0.163f, 0.680f, -0.391f, 0.633f, -0.485f};
const float kIcon_paradigm_5[] = {-0.082f, -0.997f, -0.270f, -0.864f, -0.392f, -0.715f, -0.395f, -0.296f, -0.367f, -0.263f, -0.220f, -0.343f, -0.065f, -0.518f};
const IconContour kIcon_paradigm[] = {{false, 6, kIcon_paradigm_0}, {false, 7, kIcon_paradigm_1}, {false, 5, kIcon_paradigm_2}, {false, 10, kIcon_paradigm_3}, {false, 7, kIcon_paradigm_4}, {false, 7, kIcon_paradigm_5}};
const float kIcon_edict_0[] = {-0.840f, -0.437f, -0.590f, -0.277f, -0.530f, 0.387f, -0.790f, 0.202f};
const float kIcon_edict_1[] = {-0.470f, -0.723f, -0.150f, -0.479f, -0.140f, -0.185f, -0.290f, 0.025f, -0.050f, 0.311f, -0.070f, 0.496f, -0.370f, 0.269f, -0.450f, -0.437f};
const float kIcon_edict_2[] = {0.450f, -0.437f, 0.370f, 0.269f, 0.070f, 0.496f, 0.050f, 0.311f, 0.290f, 0.025f, 0.140f, -0.185f, 0.150f, -0.479f, 0.470f, -0.723f};
const float kIcon_edict_3[] = {0.790f, 0.202f, 0.530f, 0.387f, 0.590f, -0.277f, 0.840f, -0.437f};
const IconContour kIcon_edict[] = {{false, 4, kIcon_edict_0}, {false, 8, kIcon_edict_1}, {false, 8, kIcon_edict_2}, {false, 4, kIcon_edict_3}};
const float kIcon_action_0[] = {0.176f, -0.633f, 0.198f, -0.466f, 0.673f, -0.154f, 0.670f, 0.695f, 0.194f, 0.989f, 0.485f, 1.000f, 0.884f, 0.753f, 0.902f, -0.187f, 0.855f, -0.256f};
const float kIcon_action_1[] = {-0.031f, -1.000f, -0.735f, -0.623f, -0.902f, -0.477f, -0.898f, 0.535f, -0.379f, 0.844f, -0.064f, 0.376f, 0.129f, 0.390f, 0.140f, -0.183f, 0.049f, -0.198f, -0.397f, 0.074f, -0.267f, 0.249f, -0.408f, 0.503f, -0.474f, 0.528f, -0.757f, 0.328f, -0.760f, -0.285f, -0.724f, -0.354f, -0.049f, -0.750f};
const IconContour kIcon_action[] = {{false, 9, kIcon_action_0}, {false, 17, kIcon_action_1}};
// order: Kind (Ability, UnitUpgrade, Genome, Paradigm, Edict, Action)
const IconDef kIcons[] = {{2, kIcon_ability}, {3, kIcon_upgrade}, {3, kIcon_genome}, {6, kIcon_paradigm}, {4, kIcon_edict}, {2, kIcon_action}};
