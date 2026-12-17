// milobot :: declarative menu content tables
//
// Layout mirrors the reference mock-ups: each sub page owns an optional left
// and right column, each column is a list of titled groups.
#include "menu_data.hpp"

namespace mb {
namespace menu {

#define ITEM_CHECK(l, v, d, def)             { W::Check,      l, v, "",       0.f, 0.f, def, d,  0, "", "" }
#define ITEM_CHECK_KEY(l, v, k, d, def)      { W::Check,      l, v, "",       0.f, 0.f, def, d,  0, k,  "" }
#define ITEM_CHECK_HINT(l, v, d, def, h)     { W::Check,      l, v, "",       0.f, 0.f, def, d,  0, "", h  }
#define ITEM_LABEL(l, d)                     { W::Label,      l, "", "",       0.f, 0.f, 0.f, d,  0, "", "" }
#define ITEM_COMBO(l, v, items, d, def)      { W::Combo,      l, v, items,    0.f, 0.f, def, d,  0, "", "" }
#define ITEM_MULTI(l, v, items, d, def)      { W::ComboMulti, l, v, items,    0.f, 0.f, def, d,  0, "", "" }
#define ITEM_SLIDF(l, v, fmt, lo, hi, d, d0) { W::SliderF,    l, v, fmt,      lo,  hi,  d0,  d,  0, "", "" }
#define ITEM_SLIDI(l, v, fmt, lo, hi, d, d0) { W::SliderI,    l, v, fmt,      lo,  hi,  d0,  d,  0, "", "" }
#define ITEM_TOGGLE(l, v, d, def)            { W::Toggle,     l, v, "",       0.f, 0.f, def, d,  0, "", "" }
#define ITEM_GAP                             { W::Gap,        "", "", "",     0.f, 0.f, 0.f, 0,  0, "", "" }
#define ITEM_SEC(l)                          { W::Section,    l, "", "",      0.f, 0.f, 0.f, 0,  0, "", "" }
// variants that carry an explicit horizontal nudge (the reference indents the
// level-0 slider / combobox rows of the left column by 11 design px)
#define ITEM_COMBO_X(l, v, items, d, def, x) { W::Combo,   l, v, items,    0.f, 0.f, def, d, (int8_t)(x), "", "" }
#define ITEM_MULTI_X(l, v, items, d, def, x) { W::ComboMulti, l, v, items, 0.f, 0.f, def, d, (int8_t)(x), "", "" }
#define ITEM_SLIDF_X(l, v, fmt, lo, hi, d, d0, x) { W::SliderF, l, v, fmt, lo, hi, d0, d, (int8_t)(x), "", "" }

// ---------------------------------------------------------------------------
//  combat / hitscan  (exact reproduction of the reference panels)
// ---------------------------------------------------------------------------
static const MItem kHitLeft[] = {
    ITEM_SEC("hitscan aimbot"),
    ITEM_CHECK_KEY("aimbot", "aimbot.enabled", "aimbot.key", 0, 1.f),
    ITEM_COMBO("aim mode",  "aimbot.mode",   "on key|always on|on shoot|on scope|on reload", 1, 0.f),
    ITEM_COMBO("aim style", "aimbot.style",  "smooth|fast|instant|linear|natural",          0, 0.f),
    ITEM_SLIDF("fov",       "aimbot.fov",    "%.0f deg", 0.f, 180.f, 0, 1.f),
    ITEM_COMBO("hitbox",    "aimbot.hitbox", "head|neck|chest|pelvis|stomach|nearest|auto",  0, 0.f),
    ITEM_CHECK("auto shoot", "aimbot.autoshoot", 0, 1.f),
    ITEM_CHECK("wait for headshot", "aimbot.wait_headshot", 1, 1.f),
    ITEM_CHECK("wait for charge",   "aimbot.wait_charge",   1, 0.f),
    ITEM_CHECK("wait for accuracy", "aimbot.wait_accuracy", 1, 0.f),
    ITEM_SLIDI("hit chance", "aimbot.hitchance", "off|%.0f%%", 0, 100, 1, 0.f),
    ITEM_CHECK_KEY("triggerbot", "triggerbot.enabled", "triggerbot.key", 0, 1.f),
    ITEM_CHECK("head only", "triggerbot.head_only", 1, 0.f),
    ITEM_SLIDI("delay", "triggerbot.delay", "%d ms", 0.f, 300.f, 1, 60.f),
};

static const MItem kHitRight[] = {
    ITEM_SEC("hitscan targets"),
    ITEM_MULTI_X("aim at", "aimbot.targets", "players|sentries|dispensers|teleporters|stickies|pumpkins|npcs", 0, 127.f, -16),
    ITEM_MULTI_X("ignore", "aimbot.ignore",  "friends|cloaked|invulnerable|taunting|ubercharged", 0, 7.f, -16),
    ITEM_COMBO_X("priority", "aimbot.priority","smart|closest to crosshair|closest distance|lowest health|most threatening", 0, 0.f, -16),
    ITEM_SEC("hitscan accuracy"),
    ITEM_CHECK("multi hitbox", "aimbot.multi_hitbox", 0, 1.f),
    ITEM_CHECK("multipoint",   "aimbot.multipoint",   0, 1.f),
    ITEM_SLIDF("point scale",  "aimbot.point_scale",  "%.0f%%", 0.f, 105.f, 1, 70.f),
    ITEM_CHECK("visible only", "aimbot.visible_only", 0, 1.f),
    ITEM_SEC("auto switch"),
    ITEM_CHECK("switch to secondary if lethal", "aimbot.auto_switch", 0, 0.f),
};

// ---------------------------------------------------------------------------
//  combat / projectile
// ---------------------------------------------------------------------------
static const MItem kProjLeft[] = {
    ITEM_SEC("projectile aimbot"),
    ITEM_CHECK_KEY("aimbot", "proj.enabled", "proj.key", 0, 1.f),
    ITEM_COMBO("aim mode",  "proj.mode",  "on key|always on|on shoot", 1, 0.f),
    ITEM_COMBO("aim style", "proj.style", "smooth|fast|instant|linear", 1, 0.f),
    ITEM_SLIDF("fov",       "proj.fov",   "%.0f deg", 0.f, 180.f, 0, 25.f),
    ITEM_COMBO("projectile", "proj.type", "auto|rocket|pipe|flare|arrow|cleaver|ball", 0, 0.f),
    ITEM_CHECK("auto shoot", "proj.autoshoot", 0, 1.f),
    ITEM_SLIDI("charge time", "proj.charge", "%d ms", 0.f, 1000.f, 1, 200.f),
    ITEM_CHECK("explosive radius", "proj.radius", 1, 0.f),
};

static const MItem kProjRight[] = {
    ITEM_SEC("prediction"),
    ITEM_COMBO("method", "proj.predict", "linear|velocity|acceleration|arc", 0, 0.f),
    ITEM_SLIDF("prediction scale", "proj.scale", "%.2fx", 0.f, 3.f, 0, 1.f),
    ITEM_CHECK("auto adjust gravity", "proj.gravity", 0, 1.f),
    ITEM_CHECK("ignore teammates",    "proj.ignore_team", 0, 0.f),
    ITEM_SEC("targets"),
    ITEM_MULTI("aim at", "proj.targets", "players|sentries|dispensers|teleporters|buildings", 0, 15.f),
    ITEM_CHECK("visible only", "proj.visible_only", 0, 1.f),
};

// ---------------------------------------------------------------------------
//  combat / melee
// ---------------------------------------------------------------------------
static const MItem kMeleeLeft[] = {
    ITEM_SEC("melee aimbot"),
    ITEM_CHECK_KEY("aimbot", "melee.enabled", "melee.key", 0, 0.f),
    ITEM_SLIDF("fov", "melee.fov", "%.0f deg", 0.f, 180.f, 0, 15.f),
    ITEM_CHECK("auto swing", "melee.autoswing", 0, 0.f),
    ITEM_CHECK("wait for swing", "melee.wait_swing", 1, 1.f),
    ITEM_SLIDI("swing delay", "melee.delay", "%d ms", 0.f, 500.f, 1, 90.f),
    ITEM_CHECK("silent swing", "melee.silent", 0, 1.f),
};

static const MItem kMeleeRight[] = {
    ITEM_SEC("melee filters"),
    ITEM_MULTI("aim at", "melee.targets", "players|sentries|dispensers|teleporters", 0, 15.f),
    ITEM_CHECK("ignore cloaked", "melee.ignore_cloak", 0, 1.f),
    ITEM_CHECK("ignore friends", "melee.ignore_friends", 0, 1.f),
    ITEM_SEC("misc"),
    ITEM_CHECK("auto backstab",  "melee.backstab", 0, 0.f),
    ITEM_CHECK("auto detonate",  "melee.detonate", 0, 0.f),
    ITEM_COMBO("priority", "melee.priority", "smart|distance|health", 0, 0.f),
};

// ---------------------------------------------------------------------------
//  combat / medic
// ---------------------------------------------------------------------------
static const MItem kMedicLeft[] = {
    ITEM_SEC("medic"),
    ITEM_CHECK("auto heal",        "medic.autoheal", 0, 1.f),
    ITEM_CHECK("keep beam",        "medic.keepbeam", 0, 1.f),
    ITEM_CHECK("auto uber",        "medic.autouber", 0, 0.f),
    ITEM_SLIDF("uber threshold",   "medic.uber_thresh", "%.0f%%", 0.f, 100.f, 1, 90.f),
    ITEM_CHECK("auto vaccinator",  "medic.vaccinator", 0, 0.f),
    ITEM_COMBO("resist type",      "medic.resist", "bullet|blast|fire|random", 1, 0.f),
};

static const MItem kMedicRight[] = {
    ITEM_SEC("heal priority"),
    ITEM_COMBO("target", "medic.target", "lowest health|closest|class priority|manual", 0, 0.f),
    ITEM_CHECK("ignore full health", "medic.ignore_full", 0, 1.f),
    ITEM_CHECK("ignore medics",      "medic.ignore_medics", 0, 0.f),
    ITEM_SLIDF("choke distance", "medic.choke", "%.0f u", 0.f, 600.f, 0, 250.f),
    ITEM_SEC("notifications"),
    ITEM_CHECK("uber ready alert",  "medic.alert_uber", 0, 1.f),
    ITEM_CHECK("patient died alert","medic.alert_death", 0, 0.f),
};

// ---------------------------------------------------------------------------
//  combat / pyro
// ---------------------------------------------------------------------------
static const MItem kPyroLeft[] = {
    ITEM_SEC("pyro"),
    ITEM_CHECK("auto airblast",     "pyro.airblast", 0, 1.f),
    ITEM_CHECK("airblast teammates","pyro.blast_team", 0, 0.f),
    ITEM_CHECK("reflect arrows",    "pyro.reflect_arrow", 0, 1.f),
    ITEM_CHECK("reflect rockets",   "pyro.reflect_rocket", 0, 1.f),
    ITEM_CHECK("reflect pipes",     "pyro.reflect_pipe", 0, 1.f),
    ITEM_SLIDF("airblast fov",      "pyro.fov", "%.0f deg", 0.f, 180.f, 0, 35.f),
};

static const MItem kPyroRight[] = {
    ITEM_SEC("flame aimbot"),
    ITEM_CHECK_KEY("flame aimbot", "pyro.aim", "pyro.key", 0, 0.f),
    ITEM_COMBO("burn priority", "pyro.priority", "smart|closest|lowest health", 0, 0.f),
    ITEM_CHECK("auto detonator", "pyro.detonator", 0, 0.f),
    ITEM_SLIDI("detonate delay", "pyro.det_delay", "%d ms", 0.f, 1000.f, 1, 300.f),
    ITEM_SEC("ranges"),
    ITEM_SLIDF("flamethrower range", "pyro.flame_range", "%.0f u", 0.f, 400.f, 0, 220.f),
};

// ---------------------------------------------------------------------------
//  combat / engineer
// ---------------------------------------------------------------------------
static const MItem kEngLeft[] = {
    ITEM_SEC("engineer"),
    ITEM_CHECK("auto build",     "eng.build", 0, 0.f),
    ITEM_CHECK("auto upgrade",   "eng.upgrade", 0, 0.f),
    ITEM_CHECK("auto repair",    "eng.repair", 0, 1.f),
    ITEM_CHECK("auto reload",    "eng.reload", 0, 0.f),
    ITEM_COMBO("build order", "eng.order", "sentry|dispenser|teleporter|sentry then dispenser", 1, 0.f),
    ITEM_CHECK("place teleporter", "eng.tele", 0, 0.f),
};

static const MItem kEngRight[] = {
    ITEM_SEC("combat"),
    ITEM_CHECK_KEY("wrangler aimbot", "eng.wrangle", "eng.key", 0, 0.f),
    ITEM_CHECK("auto wrangler",       "eng.auto_wrangle", 0, 0.f),
    ITEM_CHECK("sentry auto aim",     "eng.sentry_aim", 0, 0.f),
    ITEM_CHECK("shield sentry",       "eng.shield", 0, 0.f),
    ITEM_SEC("filters"),
    ITEM_MULTI("aim at", "eng.targets", "players|buildings", 0, 3.f),
    ITEM_CHECK("visible only", "eng.visible_only", 0, 1.f),
};

// ---------------------------------------------------------------------------
//  combat / backtrack
// ---------------------------------------------------------------------------
static const MItem kBackLeft[] = {
    ITEM_SEC("backtrack"),
    ITEM_CHECK("enable", "bt.enabled", 0, 0.f),
    ITEM_SLIDI("track time",  "bt.time", "%d ms", 0.f, 1000.f, 0, 400.f),
    ITEM_SLIDI("update rate", "bt.rate", "%d ms", 1.f, 100.f, 0, 20.f),
    ITEM_CHECK("prefer head", "bt.head", 0, 1.f),
    ITEM_CHECK("prefer body", "bt.body", 0, 0.f),
    ITEM_CHECK("visible only", "bt.visible", 0, 1.f),
};

static const MItem kBackRight[] = {
    ITEM_SEC("visualise"),
    ITEM_CHECK("draw real position", "bt.draw_real", 0, 0.f),
    ITEM_CHECK("draw lag position",  "bt.draw_lag",  0, 0.f),
    ITEM_COMBO("colour", "bt.colour", "accent|white|red|green", 0, 0.f),
    ITEM_SEC("filters"),
    ITEM_MULTI("apply to", "bt.targets", "players|sentries|buildings", 0, 1.f),
    ITEM_CHECK("ignore friends", "bt.ignore_friends", 0, 1.f),
};

// ---------------------------------------------------------------------------
//  visuals / esp
// ---------------------------------------------------------------------------
static const MItem kEspLeft[] = {
    ITEM_SEC("players"),
    ITEM_CHECK("enable esp",   "esp.players", 0, 1.f),
    ITEM_CHECK("box",          "esp.box", 1, 1.f),
    ITEM_CHECK("name",         "esp.name", 1, 1.f),
    ITEM_CHECK("health bar",   "esp.health", 1, 1.f),
    ITEM_CHECK("health text",  "esp.health_text", 1, 0.f),
    ITEM_CHECK("class",        "esp.class", 1, 1.f),
    ITEM_CHECK("weapon",       "esp.weapon", 1, 0.f),
    ITEM_CHECK("distance",     "esp.distance", 1, 0.f),
    ITEM_CHECK("skeleton",     "esp.skeleton", 1, 0.f),
    ITEM_CHECK("snaplines",    "esp.snapline", 1, 0.f),
};

static const MItem kEspRight[] = {
    ITEM_SEC("buildings & items"),
    ITEM_CHECK("sentries",   "esp.sentries", 0, 0.f),
    ITEM_CHECK("dispensers", "esp.dispensers", 0, 0.f),
    ITEM_CHECK("teleporters","esp.teleporters", 0, 0.f),
    ITEM_CHECK("health packs", "esp.healthpacks", 0, 0.f),
    ITEM_CHECK("ammo packs",   "esp.ammopacks", 0, 0.f),
    ITEM_SEC("world"),
    ITEM_CHECK("team mates",  "esp.teammates", 0, 0.f),
    ITEM_CHECK("local player","esp.localplayer", 0, 1.f),
    ITEM_CHECK("offscreen arrows", "esp.offscreen", 0, 0.f),
};

static const MItem kSkillsLeft[] = {
    ITEM_SEC("charms"),
    ITEM_CHECK("enable charms", "charms.enabled", 0, 0.f),
    ITEM_COMBO("style", "charms.style", "orbiting|rainbow|floating|ribbon", 1, 0.f),
    ITEM_SLIDF("size", "charms.size", "%.1f", 0.2f, 3.f, 1, 1.f),
    ITEM_SLIDF("speed", "charms.speed", "%.1f", 0.1f, 5.f, 1, 1.f),
    ITEM_CHECK("trail", "charms.trail", 1, 0.f),
};

static const MItem kSkillsRight[] = {
    ITEM_SEC("appearance"),
    ITEM_COMBO("charms style", "charms.look", "sparkle|flame|snow|music note|star", 0, 0.f),
    ITEM_CHECK("accent colour", "charms.accent", 0, 1.f),
    ITEM_CHECK("rainbow cycle", "charms.rainbow", 0, 0.f),
    ITEM_SLIDF("opacity", "charms.alpha", "%.0f%%", 0.f, 100.f, 0, 85.f),
};

static const MItem kWorldLeft[] = {
    ITEM_SEC("world modulation"),
    ITEM_CHECK("no fog",        "world.nofog", 0, 0.f),
    ITEM_CHECK("fullbright",    "world.fullbright", 0, 0.f),
    ITEM_CHECK("remove grass",  "world.nograss", 0, 0.f),
    ITEM_CHECK("remove props",  "world.noprops", 0, 0.f),
    ITEM_CHECK("skybox changer","world.skybox", 0, 0.f),
};

static const MItem kWorldRight[] = {
    ITEM_SEC("fog"),
    ITEM_COMBO("fog colour", "world.fog_colour", "custom|black|white|accent", 1, 0.f),
    ITEM_SLIDF("fog start", "world.fog_start", "%.0f", 0.f, 4000.f, 1, 300.f),
    ITEM_SLIDF("fog end",   "world.fog_end", "%.0f", 0.f, 8000.f, 1, 2000.f),
    ITEM_SEC("misc"),
    ITEM_CHECK("disable particles", "world.noparticles", 0, 0.f),
    ITEM_CHECK("custom muzzle flash", "world.muzzle", 0, 0.f),
};

static const MItem kCameraLeft[] = {
    ITEM_SEC("third person"),
    ITEM_CHECK_KEY("third person", "cam.thirdperson", "cam.key", 0, 0.f),
    ITEM_SLIDF("distance", "cam.tp_dist", "%.0f", 20.f, 400.f, 1, 150.f),
    ITEM_SLIDF("height",   "cam.tp_height", "%.0f", -100.f, 200.f, 1, 20.f),
    ITEM_CHECK("collision", "cam.tp_collide", 1, 1.f),
    ITEM_CHECK("no weapon model", "cam.no_weapon", 0, 0.f),
};

static const MItem kCameraRight[] = {
    ITEM_SEC("view"),
    ITEM_SLIDF("fov", "cam.fov", "%.0f deg", 60.f, 160.f, 0, 90.f),
    ITEM_CHECK("override fov",  "cam.fov_override", 0, 0.f),
    ITEM_CHECK("roll",          "cam.roll", 0, 0.f),
    ITEM_SLIDF("roll amount",   "cam.roll_amount", "%.0f", -90.f, 90.f, 1, 0.f),
    ITEM_CHECK("zoom",          "cam.zoom", 0, 0.f),
};

static const MItem kHudLeft[] = {
    ITEM_SEC("hud"),
    ITEM_CHECK("hide hud",        "hud.hide", 0, 0.f),
    ITEM_CHECK("custom crosshair", "hud.crosshair", 0, 1.f),
    ITEM_COMBO("crosshair style", "hud.cross_style", "cross|dot|circle|circle + dot|x", 1, 0.f),
    ITEM_SLIDF("crosshair size", "hud.cross_size", "%.0f", 1.f, 30.f, 1, 8.f),
    ITEM_SLIDF("gap", "hud.cross_gap", "%.0f", 0.f, 20.f, 1, 3.f),
};

static const MItem kHudRight[] = {
    ITEM_SEC("effects"),
    ITEM_CHECK("remove scope overlay", "hud.noscope", 0, 0.f),
    ITEM_CHECK("remove punch",         "hud.nopunch", 0, 0.f),
    ITEM_CHECK("remove flinch",        "hud.noflinch", 0, 0.f),
    ITEM_CHECK("no viewmodel sway",    "hud.nosway", 0, 0.f),
    ITEM_SEC("overlay hud"),
    ITEM_CHECK("fps counter",   "hud.fps", 0, 0.f),
    ITEM_CHECK("ping counter",  "hud.ping", 0, 0.f),
};

static const MItem kIndLeft[] = {
    ITEM_SEC("indicators"),
    ITEM_CHECK("aimbot active",  "ind.aimbot", 0, 1.f),
    ITEM_CHECK("double tap",     "ind.dt", 0, 0.f),
    ITEM_CHECK("hide shots",     "ind.hideshots", 0, 0.f),
    ITEM_CHECK("backtrack",      "ind.bt", 0, 0.f),
    ITEM_CHECK("lag compensation","ind.lagcomp", 0, 0.f),
};

static const MItem kIndRight[] = {
    ITEM_SEC("placement"),
    ITEM_COMBO("position", "ind.pos", "top left|top centre|top right|below watermark|bottom left|bottom right", 0, 3.f),
    ITEM_SLIDF("offset x", "ind.off_x", "%.0f", -500.f, 500.f, 1, 0.f),
    ITEM_SLIDF("offset y", "ind.off_y", "%.0f", -500.f, 500.f, 1, 0.f),
    ITEM_CHECK("fade when idle", "ind.fade", 0, 1.f),
};

static const MItem kStyleLeft[] = {
    ITEM_SEC("menu"),
    ITEM_COMBO("style", "style.layout", "default|nested", 0, 0.f),
    ITEM_TOGGLE("animated transitions", "style.anim", 0, 1.f),
    ITEM_SLIDF("animation speed", "style.anim_speed", "%.2fx", 0.2f, 3.f, 1, 1.f),
    ITEM_SLIDF("ui scale", "style.scale", "%.2fx", 0.7f, 1.8f, 1, 1.f),
    ITEM_SLIDI("opacity", "style.opacity", "%d", 80.f, 255.f, 1, 255.f),
};

static const MItem kStyleRight[] = {
    ITEM_SEC("behaviour"),
    ITEM_TOGGLE("block game input", "style.block_input", 0, 1.f),
    ITEM_TOGGLE("draw cursor",      "style.cursor", 0, 1.f),
    ITEM_TOGGLE("reduce motion",    "style.reduce_motion", 0, 0.f),
    ITEM_SEC("keybinds"),
    ITEM_TOGGLE("keybind list", "style.keybinds", 0, 1.f),
    ITEM_TOGGLE("watermark",    "style.watermark", 0, 1.f),
};

static const MItem kColLeft[] = {
    ITEM_SEC("palette"),
    ITEM_COMBO("preset", "col.preset", "orange|crimson|current", 0, 0.f),
    ITEM_CHECK("use accent for all highlights", "col.accent_all", 0, 1.f),
    ITEM_CHECK("colour keybinds by accent",     "col.key_accent", 0, 0.f),
};

static const MItem kColRight[] = {
    ITEM_SEC("notes"),
    ITEM_LABEL("every colour slot is editable", 0),
    ITEM_LABEL("in settings -> ui colouring", 0),
    ITEM_GAP,
    ITEM_CHECK("save palette with config", "col.save", 0, 1.f),
};

// ---------------------------------------------------------------------------
//  misc
// ---------------------------------------------------------------------------
static const MItem kMoveLeft[] = {
    ITEM_SEC("movement"),
    ITEM_CHECK_KEY("bunny hop", "move.bhop", "move.bhop_key", 0, 0.f),
    ITEM_CHECK("auto strafe",   "move.strafe", 1, 0.f),
    ITEM_COMBO("strafe mode", "move.strafe_mode", "legit|rage|slow", 1, 0.f),
    ITEM_CHECK("auto jump",     "move.autojump", 0, 0.f),
    ITEM_CHECK("edgebug",       "move.edgebug", 0, 0.f),
    ITEM_CHECK("no slowdown",   "move.noslow", 0, 0.f),
};

static const MItem kMoveRight[] = {
    ITEM_SEC("advanced"),
    ITEM_CHECK("auto peek",     "move.autopeek", 0, 0.f),
    ITEM_CHECK("auto detonate", "move.detonate", 0, 0.f),
    ITEM_CHECK_KEY("fake duck", "move.fakeduck", "move.fd_key", 0, 0.f),
    ITEM_SLIDI("duck duration", "move.fd_time", "%d ms", 0.f, 1000.f, 1, 250.f),
    ITEM_SEC("limits"),
    ITEM_SLIDI("bhop speed cap", "move.cap", "%d", 0.f, 1000.f, 0, 0.f),
};

static const MItem kGameLeft[] = {
    ITEM_SEC("game"),
    ITEM_CHECK("auto accept queue", "game.autoaccept", 0, 0.f),
    ITEM_CHECK("auto reconnect",    "game.autojoin", 0, 0.f),
    ITEM_CHECK("block game ads",    "game.noads", 0, 1.f),
    ITEM_CHECK("fast weapon switch","game.fastswitch", 0, 0.f),
};

static const MItem kGameRight[] = {
    ITEM_SEC("social"),
    ITEM_CHECK("block chat",     "game.nochat", 0, 0.f),
    ITEM_CHECK("block voice",    "game.voice", 0, 0.f),
    ITEM_CHECK("spoof ping",     "game.ping", 0, 0.f),
    ITEM_SLIDI("ping value",     "game.ping_value", "%d", 0.f, 500.f, 1, 30.f),
    ITEM_SEC("automation"),
    ITEM_CHECK_KEY("auto taunt", "game.taunt", "game.taunt_key", 0, 0.f),
};

static const MItem kExplLeft[] = {
    ITEM_SEC("exploits"),
    ITEM_CHECK("infinite double jump", "exp.idj", 0, 0.f),
    ITEM_CHECK("no fall damage",       "exp.nofall", 0, 0.f),
    ITEM_CHECK("instant reload",       "exp.reload", 0, 0.f),
    ITEM_CHECK("no spread",            "exp.nospread", 0, 0.f),
    ITEM_CHECK("no recoil",            "exp.norecoil", 0, 0.f),
};

static const MItem kExplRight[] = {
    ITEM_SEC("server"),
    ITEM_CHECK("anti afk",       "exp.antiafk", 0, 0.f),
    ITEM_CHECK("anti kick",      "exp.antikick", 0, 0.f),
    ITEM_CHECK("silent loadout", "exp.loadout", 0, 0.f),
    ITEM_CHECK("null name",      "exp.nullname", 0, 0.f),
    ITEM_SEC("warnings"),
    ITEM_LABEL("these may be detected", 0),
    ITEM_LABEL("use on community servers only", 0),
};

static const MItem kAlertLeft[] = {
    ITEM_SEC("alerts"),
    ITEM_CHECK("enemy spotted",     "alert.enemy", 0, 0.f),
    ITEM_CHECK("enemy aimed at you","alert.aimed", 0, 0.f),
    ITEM_CHECK("low health",        "alert.lowhp", 0, 1.f),
    ITEM_CHECK("out of ammo",       "alert.noammo", 0, 0.f),
    ITEM_CHECK("player joined",     "alert.join", 0, 0.f),
};

static const MItem kAlertRight[] = {
    ITEM_SEC("presentation"),
    ITEM_COMBO("style", "alert.style", "text|toast|sound|text + sound", 0, 0.f),
    ITEM_SLIDF("duration", "alert.duration", "%.1fs", 0.5f, 10.f, 1, 3.f),
    ITEM_CHECK("accent border", "alert.border", 0, 1.f),
    ITEM_SEC("volume"),
    ITEM_SLIDF("volume", "alert.volume", "%.0f%%", 0.f, 100.f, 1, 60.f),
};

// ---------------------------------------------------------------------------
//  players
// ---------------------------------------------------------------------------
static const MItem kPlayersLeft[] = {
    ITEM_SEC("player list"),
    ITEM_CHECK("show teammates", "players.team", 0, 1.f),
    ITEM_CHECK("show enemies",   "players.enemy", 0, 1.f),
    ITEM_CHECK("show steam id",  "players.steamid", 0, 1.f),
    ITEM_CHECK("show class",     "players.class", 0, 0.f),
    ITEM_SLIDF("refresh rate",   "players.refresh", "%.1fs", 0.1f, 5.f, 1, 1.f),
};

static const MItem kPlayersRight[] = {
    ITEM_SEC("actions"),
    ITEM_COMBO("default action", "players.action", "none|prioritise|ignore", 0, 0.f),
    ITEM_CHECK("confirm on clear", "players.confirm", 0, 1.f),
    ITEM_SEC("info"),
    ITEM_LABEL("click a player row to cycle", 0),
    ITEM_LABEL("prioritise / ignore / reset", 0),
};

// ---------------------------------------------------------------------------
//  tables
// ---------------------------------------------------------------------------
static const MGroup gHit[2]        = { { "hitscan aimbot", kHitLeft, (int)(sizeof(kHitLeft)/sizeof(kHitLeft[0])) },
                                       { "hitscan targets", kHitRight, (int)(sizeof(kHitRight)/sizeof(kHitRight[0])) } };
static const MGroup gProj[2]       = { { "projectile aimbot", kProjLeft, (int)(sizeof(kProjLeft)/sizeof(kProjLeft[0])) },
                                       { "prediction", kProjRight, (int)(sizeof(kProjRight)/sizeof(kProjRight[0])) } };
static const MGroup gMelee[2]      = { { "melee aimbot", kMeleeLeft, (int)(sizeof(kMeleeLeft)/sizeof(kMeleeLeft[0])) },
                                       { "melee filters", kMeleeRight, (int)(sizeof(kMeleeRight)/sizeof(kMeleeRight[0])) } };
static const MGroup gMedic[2]      = { { "medic", kMedicLeft, (int)(sizeof(kMedicLeft)/sizeof(kMedicLeft[0])) },
                                       { "heal priority", kMedicRight, (int)(sizeof(kMedicRight)/sizeof(kMedicRight[0])) } };
static const MGroup gPyro[2]       = { { "pyro", kPyroLeft, (int)(sizeof(kPyroLeft)/sizeof(kPyroLeft[0])) },
                                       { "flame aimbot", kPyroRight, (int)(sizeof(kPyroRight)/sizeof(kPyroRight[0])) } };
static const MGroup gEng[2]        = { { "engineer", kEngLeft, (int)(sizeof(kEngLeft)/sizeof(kEngLeft[0])) },
                                       { "combat", kEngRight, (int)(sizeof(kEngRight)/sizeof(kEngRight[0])) } };
static const MGroup gBack[2]       = { { "backtrack", kBackLeft, (int)(sizeof(kBackLeft)/sizeof(kBackLeft[0])) },
                                       { "visualise", kBackRight, (int)(sizeof(kBackRight)/sizeof(kBackRight[0])) } };

static const MGroup gEsp[2]        = { { "players", kEspLeft, (int)(sizeof(kEspLeft)/sizeof(kEspLeft[0])) },
                                       { "buildings & items", kEspRight, (int)(sizeof(kEspRight)/sizeof(kEspRight[0])) } };
static const MGroup gCharms[2]     = { { "charms", kSkillsLeft, (int)(sizeof(kSkillsLeft)/sizeof(kSkillsLeft[0])) },
                                       { "appearance", kSkillsRight, (int)(sizeof(kSkillsRight)/sizeof(kSkillsRight[0])) } };
static const MGroup gWorld[2]      = { { "world modulation", kWorldLeft, (int)(sizeof(kWorldLeft)/sizeof(kWorldLeft[0])) },
                                       { "fog", kWorldRight, (int)(sizeof(kWorldRight)/sizeof(kWorldRight[0])) } };
static const MGroup gCam[2]        = { { "third person", kCameraLeft, (int)(sizeof(kCameraLeft)/sizeof(kCameraLeft[0])) },
                                       { "view", kCameraRight, (int)(sizeof(kCameraRight)/sizeof(kCameraRight[0])) } };
static const MGroup gHud[2]        = { { "hud", kHudLeft, (int)(sizeof(kHudLeft)/sizeof(kHudLeft[0])) },
                                       { "effects", kHudRight, (int)(sizeof(kHudRight)/sizeof(kHudRight[0])) } };
static const MGroup gInd[2]        = { { "indicators", kIndLeft, (int)(sizeof(kIndLeft)/sizeof(kIndLeft[0])) },
                                       { "placement", kIndRight, (int)(sizeof(kIndRight)/sizeof(kIndRight[0])) } };
static const MGroup gStyle[2]      = { { "menu", kStyleLeft, (int)(sizeof(kStyleLeft)/sizeof(kStyleLeft[0])) },
                                       { "behaviour", kStyleRight, (int)(sizeof(kStyleRight)/sizeof(kStyleRight[0])) } };
static const MGroup gCol[2]        = { { "palette", kColLeft, (int)(sizeof(kColLeft)/sizeof(kColLeft[0])) },
                                       { "notes", kColRight, (int)(sizeof(kColRight)/sizeof(kColRight[0])) } };

static const MGroup gMove[2]       = { { "movement", kMoveLeft, (int)(sizeof(kMoveLeft)/sizeof(kMoveLeft[0])) },
                                       { "advanced", kMoveRight, (int)(sizeof(kMoveRight)/sizeof(kMoveRight[0])) } };
static const MGroup gGame[2]       = { { "game", kGameLeft, (int)(sizeof(kGameLeft)/sizeof(kGameLeft[0])) },
                                       { "social", kGameRight, (int)(sizeof(kGameRight)/sizeof(kGameRight[0])) } };
static const MGroup gExpl[2]       = { { "exploits", kExplLeft, (int)(sizeof(kExplLeft)/sizeof(kExplLeft[0])) },
                                       { "server", kExplRight, (int)(sizeof(kExplRight)/sizeof(kExplRight[0])) } };
static const MGroup gAlert[2]      = { { "alerts", kAlertLeft, (int)(sizeof(kAlertLeft)/sizeof(kAlertLeft[0])) },
                                       { "presentation", kAlertRight, (int)(sizeof(kAlertRight)/sizeof(kAlertRight[0])) } };

static const MGroup gPlayers[2]    = { { "player list", kPlayersLeft, (int)(sizeof(kPlayersLeft)/sizeof(kPlayersLeft[0])) },
                                       { "actions", kPlayersRight, (int)(sizeof(kPlayersRight)/sizeof(kPlayersRight[0])) } };
static const MPage gPlayersPage    = { "player list", gPlayers, 1, gPlayers + 1, 1 };

static const MPage gCombatPages[] = {
    { "hitscan",    gHit,   1, gHit + 1,   1 },
    { "projectile", gProj,  1, gProj + 1,  1 },
    { "melee",      gMelee, 1, gMelee + 1, 1 },
    { "medic",      gMedic, 1, gMedic + 1, 1 },
    { "pyro",       gPyro,  1, gPyro + 1,  1 },
    { "engineer",   gEng,   1, gEng + 1,   1 },
    { "backtrack",  gBack,  1, gBack + 1,  1 },
};
static const MPage gVisualsPages[] = {
    { "esp",        gEsp,    1, gEsp + 1,    1 },
    { "charms",     gCharms, 1, gCharms + 1, 1 },
    { "world",      gWorld,  1, gWorld + 1,  1 },
    { "camera",     gCam,    1, gCam + 1,    1 },
    { "hud",        gHud,    1, gHud + 1,    1 },
    { "indicators", gInd,    1, gInd + 1,    1 },
    { "style",      gStyle,  1, gStyle + 1,  1 },
    { "colors",     gCol,    1, gCol + 1,    1 },
};
static const MPage gMiscPages[] = {
    { "movement", gMove,  1, gMove + 1,  1 },
    { "game",     gGame,  1, gGame + 1,  1 },
    { "exploits", gExpl,  1, gExpl + 1,  1 },
    { "alerts",   gAlert, 1, gAlert + 1, 1 },
    { "player list", gPlayers, 1, gPlayers + 1, 1 },
};

const MTop kTops[] = {
    { "combat",  gCombatPages,  (int)(sizeof(gCombatPages)/sizeof(gCombatPages[0])) },
    { "visuals", gVisualsPages, (int)(sizeof(gVisualsPages)/sizeof(gVisualsPages[0])) },
    { "misc",    gMiscPages,    (int)(sizeof(gMiscPages)/sizeof(gMiscPages[0])) },
    { "players", nullptr,       0 },
    { "settings",nullptr,       0 },
    { "search",  nullptr,       0 },
};
const int kTopCount = (int)(sizeof(kTops) / sizeof(kTops[0]));

const MPage* players_page() { return &gPlayersPage; }

// ---------------------------------------------------------------------------
//  cvar declaration
// ---------------------------------------------------------------------------
int item_var(const MItem& it) {
    switch (it.kind) {
        case W::Check:
        case W::Toggle: {
            int id = var_find(it.var);
            if (id < 0) id = var_declare(it.var, VarType::Bool, it.def, 0.f, 1.f);
            return id;
        }
        case W::Combo:
        case W::ComboMulti: {
            int id = var_find(it.var);
            if (id < 0) id = var_declare(it.var, VarType::Int, it.def, 0.f, 1e9f);
            return id;
        }
        case W::SliderF: {
            int id = var_find(it.var);
            if (id < 0) id = var_declare(it.var, VarType::Float, it.def, it.lo, it.hi);
            return id;
        }
        case W::SliderI: {
            int id = var_find(it.var);
            if (id < 0) id = var_declare(it.var, VarType::Int, it.def, it.lo, it.hi);
            return id;
        }
        default: return -1;
    }
}

static void walk(const MPage* pages, int npages) {
    for (int p = 0; p < npages; ++p) {
        for (int side = 0; side < 2; ++side) {
            const MGroup* groups = side == 0 ? pages[p].left : pages[p].right;
            int ng = side == 0 ? pages[p].nleft : pages[p].nright;
            for (int g = 0; g < ng; ++g) {
                for (int i = 0; i < groups[g].n; ++i) {
                    const MItem& it = groups[g].items[i];
                    item_var(it);
                    if (it.keyvar && *it.keyvar) {
                        if (var_find(it.keyvar) < 0)
                            var_declare(it.keyvar, VarType::Key, 0.f, 0.f, 255.f);
                    }
                }
            }
        }
    }
}

void declare_vars() {
    walk(gCombatPages,  (int)(sizeof(gCombatPages)/sizeof(gCombatPages[0])));
    walk(gVisualsPages, (int)(sizeof(gVisualsPages)/sizeof(gVisualsPages[0])));
    walk(gMiscPages,    (int)(sizeof(gMiscPages)/sizeof(gMiscPages[0])));
    walk(&gPlayersPage, 1);
}

} // namespace menu
} // namespace mb
