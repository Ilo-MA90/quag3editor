# makes src/campaign_levels.inc from the campaign folder (001.q3l ... 100.q3l): the levels go inside the program
import glob, os, sys
here = os.path.dirname(os.path.abspath(__file__)); top = os.path.dirname(here)
fs = sorted(glob.glob(os.path.join(top, 'campaign', '*.q3l')))
out = ["// Quagmire 3: the game's own 100 levels, inside the program (the Switch plays them in order).",
       "// Made from the campaign folder by tools/make_campaign.py; each is a level file, as the editor saves it.",
       "struct CampaignLevel { const char* name; const char* text; };", "static const CampaignLevel kCampaign[] = {"]
for f in fs:
    t = open(f).read()
    out.append('  {"%s", R"Q3L(%s)Q3L"},' % (os.path.basename(f)[:-4], t))
out += ["};", "static const int kCampaignCount = %d;" % len(fs)]
open(os.path.join(top, 'src', 'campaign_levels.inc'), 'w').write('\n'.join(out) + '\n')
print(len(fs), 'levels')
