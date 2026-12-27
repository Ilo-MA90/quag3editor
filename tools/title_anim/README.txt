Makes src/title_anim.inc (the Switch title screen in layers, as QOI images) from the title picture and the art
pack's layers. Run split.py (splits the sky into a still backdrop, the clouds and the small stars, and keeps the
logo, title, moon, planet and figure with a soft halo of their own sky), then build_assets.py. Paths at the top of
each: the title picture (the one in the game), and the art pack folder (its stars, logo mask, horizon glow, Press
Start and planet bands are used; its colours were off, so its other layers are not).
