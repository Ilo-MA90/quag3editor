// Ninja El: its one level, the arena (a survival level: waves of enemies, no exit). Edit levels/arena.q3l in the
// Quagmire 3 editor, then paste it here.
struct CampaignLevel { const char* name; const char* text; };
static const CampaignLevel kCampaign[] = {
  {"001", R"Q3L(quagmire3-level 1
name The Arena
background 66
tiles 3
survival
start 320 380
floor 20,380 620,380
floor 60,335 200,335
floor 440,335 580,335
floor 250,290 390,290
floor 90,245 190,245
floor 450,245 550,245
floor 280,200 360,200
)Q3L"},
};
static const int kCampaignCount = 1;
