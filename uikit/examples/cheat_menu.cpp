#include "cheat_menu.hpp"

namespace uikit {
namespace example {

Menu makeCheatMenu() {
    MenuBuilder ui("milobot");

    // ------------------------------------------------------------------ combat
    auto combat = ui.tab("combat");

    {
        auto page = combat.page("hitscan");
        auto left = page.left("hitscan aimbot");
        left.section("hitscan aimbot")
            .check("aimbot.enabled", "aimbot", true, "aimbot.key")
            .combo("aimbot.mode", "aim mode", {"on key", "always on", "on shoot"}, 0)
            .combo("aimbot.style", "aim style", {"smooth", "fast", "instant"}, 0)
            .slider_float("aimbot.fov", "fov", 1.0, 0.0, 180.0, "%.0f deg")
            .combo("aimbot.hitbox", "hitbox", {"head", "neck", "chest", "pelvis"}, 0)
            .check("aimbot.autoshoot", "auto shoot", true)
            .check("aimbot.wait_headshot", "wait for headshot", true, {}, 1)
            .slider_int("aimbot.hitchance", "hit chance", 0, 0, 100, "%.0f%%", 1)
            .check("triggerbot.enabled", "triggerbot", true, "triggerbot.key")
            .slider_int("triggerbot.delay", "delay", 60, 0, 300, "%d ms", 1);

        auto right = page.right("hitscan targets");
        right.section("hitscan targets")
            .multi("aimbot.targets", "aim at",
                   {"players", "sentries", "dispensers", "teleporters", "stickies"}, 7)
            .multi("aimbot.ignore", "ignore", {"friends", "cloaked", "invulnerable"}, 7, 0, -16.0f)
            .combo("aimbot.priority", "priority",
                   {"smart", "closest to crosshair", "closest distance", "lowest health"}, 0)
            .section("hitscan accuracy")
            .check("aimbot.multi_hitbox", "multi hitbox", true)
            .check("aimbot.multipoint", "multipoint", true)
            .slider_float("aimbot.point_scale", "point scale", 70.0, 0.0, 105.0, "%.0f%%")
            .check("aimbot.visible_only", "visible only", true)
            .section("auto switch")
            .check("aimbot.auto_switch", "switch to secondary if lethal", false);
    }

    {
        auto page = combat.page("projectile");
        auto left = page.left("projectile aimbot");
        left.section("projectile aimbot")
            .check("proj.enabled", "aimbot", true, "proj.key")
            .combo("proj.mode", "aim mode", {"on key", "always on", "on shoot"}, 0)
            .slider_float("proj.fov", "fov", 25.0, 0.0, 180.0, "%.0f deg")
            .combo("proj.type", "projectile",
                   {"auto", "rocket", "pipe", "flare", "arrow", "cleaver", "ball"}, 0)
            .check("proj.autoshoot", "auto shoot", true);
        auto right = page.right("prediction");
        right.section("prediction")
            .combo("proj.predict", "method", {"linear", "velocity", "acceleration", "arc"}, 0)
            .slider_float("proj.scale", "prediction scale", 1.0, 0.0, 3.0, "%.2fx")
            .check("proj.gravity", "auto adjust gravity", true)
            .check("proj.ignore_team", "ignore teammates", false);
    }

    // ----------------------------------------------------------------- visuals
    auto visuals = ui.tab("visuals");
    {
        auto page = visuals.page("esp");
        auto left = page.left("players");
        left.section("players")
            .check("esp.enabled", "enabled", true, "esp.key")
            .check("esp.name", "name", true)
            .check("esp.health", "health bar", true)
            .check("esp.distance", "distance", true)
            .slider_int("esp.max_distance", "max distance", 150, 10, 400, "%d m");
        auto right = page.right("buildings & items");
        right.section("buildings & items")
            .check("esp.buildings", "buildings", true)
            .check("esp.items", "items", true)
            .slider_float("esp.opacity", "opacity", 0.85, 0.1, 1.0, "%.2f");
    }
    {
        auto page = visuals.page("colors");
        auto left = page.left("filters");
        left.section("filters")
            .label("visual overrides")
            .color("esp.enemy_color", "enemy", Color{1.0f, 0.2f, 0.2f, 1.0f})
            .color("esp.team_color", "teammate", Color{0.2f, 0.8f, 1.0f, 1.0f})
            .gap()
            .check("esp.through_walls", "show through walls", false);
    }

    // -------------------------------------------------------------------- misc
    auto misc = ui.tab("misc");
    {
        auto page = misc.page("movement");
        auto left = page.left("movement");
        left.section("movement")
            .check("bhop.enabled", "bunny hop", true, "bhop.key")
            .check("bhop.auto_strafe", "auto strafe", true, {}, 1)
            .check("speed.enabled", "speed hack", false, "speed.key")
            .slider_float("speed.value", "speed", 1.5, 0.25, 10.0, "%.2fx")
            .toggle("thirdperson.enabled", "third person", false)
            .slider_float("thirdperson.distance", "distance", 150.0, 50.0, 500.0, "%.0f");
        auto right = page.right("misc");
        right.section("misc")
            .button("reset movement")
            .button("save config")
            .keybind("menu.toggle_key", "menu key", 0x2D)
            .text("player.note", "note", "default text");
    }

    // ---------------------------------------------------------------- settings
    auto settings = ui.tab("settings");
    {
        auto page = settings.page("settings");
        auto left = page.left("interface");
        left.section("interface")
            .toggle("ui.watermark", "watermark", true)
            .toggle("ui.keybinds", "keybind list", true)
            .toggle("ui.cursor", "draw cursor", true)
            .text("ui.name", "ui name", "milobot")
            .text("ui.game", "game name", "Team Fortress 2");
        auto right = page.right("configuration");
        right.section("configuration")
            .text("config.name", "new config", "default")
            .button("load")
            .button("save")
            .button("delete");
    }

    return ui.take();
}

}  // namespace example
}  // namespace uikit