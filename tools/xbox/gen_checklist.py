#!/usr/bin/env python3
"""Writes docs/FEATURES.md: every row of the original Leonida menu (from
xbox/src/menu_pages.h, generated from the PS5 menu), with what the Xbox port
does with it.

  - ported: features.c marks the row live (find(PG_X, "label") and the
    specials below). stub(PG_X, "label") rows are looked up but left "not
    ported yet": no handler, or the old one did the wrong thing.
  - verified: a self-test that checks the result with the game's own getters
    passed
  - runs: a self-test only checks that the row runs without breaking the game
  - test fails: the row's self-test failed on the last run that ran it

Self-test results are kept in tests/results.tsv; pass leonida.log
files as arguments to merge their "selftest: NAME PASS|FAIL" lines in first.

  tools/xbox/gen_checklist.py [xbox/build/leonida.log ...]
"""
import os
import re
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
PAGES_H = os.path.join(ROOT, "xbox/src/menu_pages.h")
FEATURES_DIR = os.path.join(ROOT, "xbox/src/features")  # features.c includes these pieces
RESULTS = os.path.join(ROOT, "tests/results.tsv")
OUT = os.path.join(ROOT, "docs/FEATURES.md")

# Which rows each self-test covers, and whether it checks the result
# ("verified") or only that the row runs ("runs").
TESTS = {
    "vspawn": ("verified", [(0x26, "*"), (0x5a, "Spawn inside"), (0x5a, "Delete previous spawn"),
                            (0x5a, "Delete last spawned")]),
    "givew": ("verified", [(0x2f, "*")]),
    "model": ("verified", [(0x11, "*"), (0x13, "Back to my character")]),
    "heal": ("verified", [(0x31, "Full heal")]),
    "god": ("runs", [(0x31, "God mode")]),
    "clear": ("verified", [(0x33, "Clear wanted level")]),
    "never": ("verified", [(0x33, "Never wanted")]),
    "max": ("verified", [(0x33, "Max wanted level")]),
    "stars": ("verified", [(0x33, "Set wanted stars"), (0x33, "Wanted level"), (0x33, "Police")]),
    "clock": ("verified", [(0x20, "Noon 12:00"), (0x20, "+1 hour"), (0x20, "-1 hour")]),
    "freeze": ("verified", [(0x20, "Freeze time")]),
    "slider": ("verified", [(0x20, "Hour"), (0x20, "Minute")]),
    "invisible": ("verified", [(0xcf, "Invisible")]),
    "alpha": ("verified", [(0xcf, "Invisible alpha (%)")]),
    "stamina": ("verified", [(0xcd, "Infinite stamina")]),
    "police": ("runs", [(0x33, "Police ignore me")]),
    "autoflip": ("verified", [(0x25, "Auto flip")]),
    "destroy": ("verified", [(0x25, "Destroy body")]),
    "natural": ("runs", [(0x1e, "Natural weather"), (0x1e, "Hold the picked weather"), (0x1e, "Thunderstorm")]),
    "weapon": ("runs", [(0x2e, "Infinite ammo"), (0x2e, "No reload"), (0x2e, "Max ammo"), (0x2e, "Refill clip")]),
    "body": ("runs", [(0xcd, "No ragdoll"), (0xcd, "Infinite breath"), (0xcd, "Sweat (%)"), (0xcd, "Lock sweat"),
                      (0xcf, "Everyone ignores you"), (0xcd, "Clean player")]),
    "move": ("runs", [(0xce, "Super run"), (0xce, "Run speed"), (0xce, "Slow motion")]),
    "v_repair": ("verified", [(0x25, "Repair vehicle")]),
    "v_engine": ("verified", [(0x25, "Fix engine")]),
    "v_tyres": ("verified", [(0x25, "Bulletproof tyres")]),
    "v_lock": ("verified", [(0x25, "Lock doors")]),
    "v_misc": ("runs", [(0x25, "Alarm"), (0x25, "Open doors"), (0x25, "Dirt (%)"), (0x25, "Lights"), (0x25, "God mode"),
                        (0x25, "No visual damage"), (0x25, "Boost now"), (0x25, "Wash")]),
    "v_flip": ("verified", [(0x25, "Flip upright")]),
    "v_burst": ("verified", [(0x25, "Burst tyres")]),
    "v_kill": ("verified", [(0x25, "Kill engine")]),
    "v_explode": ("verified", [(0x25, "Explode vehicle")]),
    "suicide": ("verified", [(0xcd, "Suicide")]),
    "infhealth": ("verified", [(0xcd, "Infinite health (ragdoll)")]),
    "noclip": ("verified", [(0xce, "No clip (L1/R1 down/up, L3 fast)"), (0xce, "No clip speed")]),
    "walls": ("verified", [(0xce, "Walk through walls")]),
    "jump": ("verified", [(0xce, "Super jump"), (0xce, "Jump height")]),
    "undetect": ("runs", [(0xcf, "Undetectable (NPCs and police can't see you)")]),
    "forcefield": ("verified", [(0xd0, "Forcefield")]),
    # "armour" (0x31 "Refill armour"): see UNTESTABLE
    "firstperson": ("verified", [(0x31, "First person (on foot)")]),
    "possess": ("verified", [(0xd0, "Possess radius (m)"), (0xd0, "Possess nearest ped"),
                             (0xd0, "Return to my character"), (0xd0, "Hold Square to possess")]),
    "wanted_more": ("verified", [(0x33, "Freeze wanted level"), (0x33, "Police difficulty")]),
    "time_sync": ("verified", [(0x20, "Sync with console clock"), (0x20, "Console time"),
                               (0x20, "Midnight 00:00"), (0x20, "Dawn 05:00"), (0x20, "Morning 08:00"),
                               (0x20, "Noon 12:00"), (0x20, "Afternoon 16:00"), (0x20, "Sunset 19:00"),
                               (0x20, "Night 22:00")]),
    "teleport": ("verified", [(0x0b, "Save current position"), (0x0b, "Teleport to saved position"),
                              (0x59, "Teleport forward"), (0x59, "Forward distance (m)"),
                              (0x59, "Teleport up"), (0x59, "Teleport up altitude (m)"),
                              (0x59, "Teleport to space (4 km)"), (0x59, "Reveal map (fog of war)")]),
    "tp_veh": ("verified", [(0x58, "Nearest vehicle"), (0x58, "Nearest: not closer than (m)"),
                            (0x58, "Last used vehicle"), (0x58, "Launch vehicle up")]),
    "world": ("runs", [(0x1d, "Blackout"), (0x56, "Radius (m)"), (0x56, "Vehicles"), (0x56, "Peds"),
                       (0x56, "Animals"), (0x56, "Objects"), (0x56, "Clear area")]),
    "fun_nearby": ("runs", [(0xd2, "Nearby radius (m)"), (0xd2, "Kill nearby peds"), (0xd2, "Explode nearby peds"),
                            (0xd2, "Nearby peds into the sky"), (0xd2, "Knock down nearby peds"),
                            (0xd2, "Set nearby peds on fire"), (0xd2, "Everyone flees"),
                            (0xd2, "Explode nearby vehicles"), (0xd2, "Launch nearby vehicles"),
                            (0xd2, "Kill nearby engines"), (0xd2, "Burst nearby tyres"),
                            (0xd2, "Set off car alarms"), (0xd2, "Disco lights")]),
    "consumables": ("verified", [(0x63, "Amount")]),
    "stats": ("verified", [(0x32, "Relationship"), (0x32, "Relationship points"),
                           (0x32, "Criminal profile"), (0x32, "Reset profile"),
                           (0x32, "Max health"), (0x32, "Max stamina"),
                           (0x32, "Max melee stamina"), (0x32, "Max focus"), (0x32, "Max all")]),
    "v_drive": ("runs", [(0x25, "No contact (pass through cars)"), (0x25, "Nitro (fire with L3)"),
                         (0x25, "Infinite nitro"), (0x25, "Jump (L3)"),
                         (0x25, "Flying car (R1 up, R1 twice glides down)"), (0x25, "Flying top speed"),
                         (0x25, "No speed cap (over 335 mph)"), (0x25, "R2 boost to (km/h, 0 = off)"),
                         (0x25, "Stick to ground"), (0x25, "Drive in air"), (0x25, "Drive on water"),
                         (0x25, "Speedometer"), (0x25, "Max performance"), (0x25, "Neon underglow")]),
    "preview": ("verified", [(0x04, "Toggle"), (0x04, "Toggle (on by default)"), (0x04, "Int slider"),
                             (0x04, "Float slider"), (0x04, "Signed slider"), (0x04, "List"),
                             (0x04, "Info"), (0x04, "Reset preview values"),
                             (0x05, "Nested toggle"), (0x05, "Depth")]),
    "drunk": ("verified", [(0x4e, "Drunk mode")]),
    "fun_world": ("runs", [(0x4e, "Slow motion"), (0xd1, "Chaos mode"), (0xd1, "Chaos every (s)"),
                           (0xd1, "Ped chaos"), (0xd1, "Lightning strike (aim)"), (0xd1, "Lightning storm"),
                           (0xd3, "Launch everything into the sky"), (0xd3, "Launch everything (loop)"),
                           (0xd3, "Crazy traffic"), (0xd3, "Magnet mode"), (0xd3, "Pinball mode"),
                           (0xd3, "Blood & gore"), (0xd4, "No gravity (nearby)"), (0xd4, "Meteor shower"),
                           (0xd4, "Fireworks"), (0xd4, "Money rain"), (0xd4, "Black hole"),
                           (0xd4, "Black hole strength"), (0xd4, "Black hole follows aim"),
                           (0xbe, "Clear effect"), (0x1e, "Waves & wind"), (0x1e, "Clouds"),
                           (0x24, "Water level (m)"), (0x24, "Water look"), (0x24, "Wave height")]),
    "weapon_more": ("runs", [(0xdd, "Aimbot (hold L2)"), (0xdd, "Silent aim"), (0xdd, "Silent aim mode"),
                             (0xdd, "Aim at"), (0xdd, "Target animals"), (0xdd, "Target police"),
                             (0xdd, "Target people in vehicles"), (0xdd, "No recoil"), (0xdd, "No sway"),
                             (0xde, "Explosive bullets"), (0xde, "One shot kill"), (0xde, "Rapid fire (hold R2)"),
                             (0xdf, "Teleport gun"), (0xdf, "Gravity gun (hold R2)"), (0xdf, "Black hole"),
                             (0xdf, "Black hole strength"), (0xdf, "Shoot anywhere"), (0xdf, "Super punch"),
                             (0xdf, "Punch power"), (0xdf, "Explosive punch"), (0xdf, "One hit kill (melee)")]),
    "misc_view": ("runs", [(0x21, "Time while menu is open"), (0x60, "FOV (50 = game)"), (0x60, "Reset FOV"),
                           (0x60, "Driving camera"), (0x60, "First person in vehicles (?)"), (0x22, "Clear effect"),
                           (0x61, "No vignette"), (0x61, "No depth of field"), (0x61, "No dark edges"),
                           (0x61, "No lens flare")]),
    "notify": ("runs", [(0x15, "Help text"), (0x15, "Help text, timed 10 s"), (0x15, "Ticker"),
                        (0x15, "Toast"), (0x15, "Toast, skinny"), (0x15, "Toast, special"),
                        (0x15, "Game update banner"), (0x15, "Central message"), (0x15, "Objective text"),
                        (0x15, "Clear help and objective")]),
    "menu_sound": ("runs", [(0x04, "Action (plays a sound)")]),
    "media": ("verified", [(0x03, "*"), (0x07, "*"), (0x08, "*"), (0x0a, "*")]),
    "lang": ("verified", [(0x34, "Language file")]),
    "lang_info": ("verified", [(0x34, "Language")]),
    "clouds": ("verified", [(0x1e, "Clouds")]),
    "clear_objects": ("verified", [(0x56, "Objects")]),
    "esp_objects": ("verified", [(0x1c, "Object model hashes")]),
    "water": ("verified", [(0x24, "Water level (m)"), (0x24, "Water look")]),
    "gore": ("verified", [(0xd3, "Blood & gore")]),
    "fly_ufo": ("verified", [(0xbe, "Fly UFO")]),
    "cons_hand": ("verified", [(0x63, "Spawn to"), (0x63, "Hand")]),
    "vfx_patches": ("runs", [(0x61, "No vignette"), (0x61, "No depth of field"), (0x61, "No dark edges"),
                             (0x61, "No lens flare"), (0xc0, "No Bloom"), (0xc0, "No Dark Edges"),
                             (0xc0, "No Motion Blur"), (0xc0, "No Vignette"), (0xc0, "No depth of field"),
                             (0xc0, "No lens flare"), (0xc0, "Uncensored")]),
    "view_cam": ("runs", [(0x60, "FOV (50 = game)"), (0x60, "Reset FOV"), (0x60, "Driving camera")]),
    "cashbag": ("verified", [(0x5d, "Cash in bag"), (0x5d, "Drop stash bag"), (0xd4, "Money rain")]),
    "notify_game": ("verified", [(0x15, "Toast"), (0x15, "Game update banner"), (0x15, "Central message"),
                                 (0x15, "Objective text")]),
    "pedchaos": ("verified", [(0xd1, "Ped chaos")]),
    "chaos": ("verified", [(0xd1, "Chaos mode"), (0xd1, "Chaos every (s)")]),
    "zombies": ("verified", [(0xd1, "Zombie mode"), (0xd1, "Zombies")]),
    "bhaim": ("verified", [(0xd4, "Black hole follows aim")]),
    "blipsweep": ("runs", [(0x5c, "Remove leftover map icons (50 m)")]),
    "batch7_tp": ("runs", [(0x0b, "Teleport to waypoint"), (0x0b, "Auto teleport to waypoint"),
                           (0x0b, "Teleport to objective"), (0x58, "Nearest: type")]),
    "batch7_ui": ("runs", [(0x3d, "Hotkeys (R3 + button)"), (0x3d, "First person"), (0x3d, "Vehicle boost"),
                           (0x3d, "No clip"), (0x3d, "God mode"), (0x3d, "Teleport to waypoint")]),
    "batch7_misc": ("runs", [(0x3f, "Play on"), (0x3f, "Radius (m)"), (0x3f, "Type animation (dict clip)"),
                             (0x3f, "Type facial animation (dict clip)"), (0x3f, "Loop"),
                             (0x3f, "Blend (smooth loop)"), (0x3f, "Stop animation"), (0x3f, "Sync with partner (?)"),
                             (0x5a, "Spawn inside"), (0x5a, "Delete previous spawn"),
                             (0x5a, "Spawn customized"), (0x5a, "Delete last spawned"),
                             (0x5c, "Delete last object"), (0x5c, "Delete all objects"),
                             (0x5c, "Delete spawned animals"), (0x5c, "Remove leftover map icons (50 m)"),
                             (0x5e, "Freeze spawned objects"), (0x5e, "Show spawned on map")]),
    "batch8": ("runs", [(0x33, "Crimes add no stars"), (0x25, "Remove tracker (no police)"),
                        (0x25, "Remove trackers on nearby cars"), (0x42, "Delete all bodyguards"),
                        (0x42, "Kill all bodyguards"), (0x42, "Stop animation"),
                        (0x42, "Revive dead ped next to me"), (0x42, "Invincible"),
                        (0x42, "Follow me"), (0x42, "Attack my target"), (0x42, "Count"),
                        (0x42, "Weapon"), (0x42, "Formation"), (0x42, "Spacing (m)")]),
    "effects": ("verified", [(0x23, "*")]),
    "objects": ("verified", [(0x41, "*"), (0x4c, "Spawned entities (list)"), (0x4c, "Edit entity: Place in front of me"),
                             (0x4c, "Edit entity: Freeze"), (0x5c, "Delete last object"),
                             (0x5c, "Delete all objects")]),
    "spawnped": ("verified", [(0x4a, "*"), (0x5c, "Delete spawned animals")]),
    "handling": ("verified", [(0x2d, "Top speed (%)"), (0x2d, "Reset handling")]),
    "handling_mem": ("verified", [(0x2d, "Engine power"), (0x2d, "Ride height")]),
    "handling_more": ("verified", [(0x2d, "Brake force"), (0x2d, "Handbrake"), (0x2d, "Grip"), (0x2d, "Slide grip"),
                                   (0x2d, "Mass"), (0x2d, "Steering lock")]),
    "make_pv": ("verified", [(0x25, "Make personal vehicle")]),
    "weap_putback": ("verified", [(0xdc, "Put moved weapons back"), (0xdc, "Remove all weapons (reset owned)")]),
    "norecoil": ("verified", [(0xdd, "No recoil"), (0xdd, "No sway")]),
    "pv_list": ("verified", [(0x10, "*")]),
    "maploc": ("verified", [(0x45, "*")]),
    "cleararea": ("verified", [(0x56, "Vehicles"), (0x56, "Peds"), (0x56, "Clear area")]),
    "extras": ("verified", [(0x5d, "Animal"), (0x5d, "Spawn animal"), (0x5d, "Raining animals"),
                            (0x5d, "Rain max count")]),
    "guards": ("verified", [(0x42, "Spawn bodyguard(s)"), (0x42, "Delete all bodyguards"),
                            (0x42, "Kill all bodyguards"), (0x42, "Invincible"), (0x42, "Follow me"), (0x42, "Count"),
                            (0x42, "Weapon"), (0x42, "Formation"), (0x42, "Spacing (m)")]),
    "melee": ("verified", [(0xdf, "Super punch"), (0xdf, "Punch power"), (0xdf, "Explosive punch"),
                           (0xdf, "One hit kill (melee)")]),
    "shootguns": ("verified", [(0xdf, "Shoot vehicles"), (0xdf, "Shoot peds")]),
    "anywhere": ("verified", [(0xdf, "Shoot anywhere")]),
    "hotkeys": ("verified", [(0x3d, "Hotkeys (R3 + button)"), (0x3d, "God mode")]),
    "rapid": ("verified", [(0xde, "Rapid fire (hold R2)")]),
    "guardatk": ("verified", [(0x42, "Attack my target")]),
    "mapblips": ("verified", [(0x5e, "Show spawned on map")]),
    "aimbot": ("verified", [(0xdd, "Aimbot (hold L2)"), (0xdd, "Silent aim"), (0xdd, "Aim at"),
                            (0xdd, "Target police")]),
    "places": ("verified", [(0x0c, "*"), (0x0d, "*"), (0x0e, "*"), (0x0b, "Strip clubs"), (0x0b, "Nightclubs")]),
    "anims": ("verified", [(0x46, "*"), (0x47, "*")]),
    "quick": ("verified", [(0x46, "*")]),
    "keepw": ("verified", [(0x13, "Keep weapons on model change")]),
    "allobj": ("verified", [(0x48, "*")]),
    "cattle": ("verified", [(0xbe, "Ufo Abduction Cattle")]),
    "hiddenw": ("verified", [(0x30, "*")]),
    "layout": ("runs", [(0x3c, l) for l in ["Menu scale", "Menu width", "Max visible options", "Header height",
                                             "Row height", "Corner radius", "Anchor", "Horizontal offset",
                                             "Vertical offset", "Header images", "Link text", "Footer", "Scrollbar",
                                             "Version text", "Reset layout"]]),
    "money": ("verified", [(0x32, "Add cash"), (0x32, "Remove cash")]),
    "bank": ("verified", [(0x32, "Add bank"), (0x32, "Remove bank")]),
    "spawn": ("runs", [(0xd0, "Clone yourself"), (0xd0, "Delete clones"), (0x42, "Spawn bodyguard(s)"),
                       (0xd1, "Zombie mode"), (0xd1, "Zombies"), (0x5d, "Cash in bag"), (0x5d, "Drop stash bag"),
                       (0x5d, "Animal"), (0x5d, "Spawn animal"), (0x5d, "Raining animals"), (0x5d, "Rain max count"),
                       (0xbe, "Fly UFO")]),
    "v_fuel": ("verified", [(0x25, "Refill fuel & charger"), (0x25, "Infinite fuel"), (0x25, "Empty fuel"),
                            (0x25, "Spawn by name (type it)")]),
    "stance": ("runs", [(0x6e, "Reset to stock")]),
    "vpaint": ("verified", [(0x2a, "Colour"), (0x2a, "Finish"), (0x2a, "Rainbow paint"), (0x2a, "Rainbow speed")]),
    "vstyle": ("verified", [(0x5a, "Random style")]),
    "vcust": ("verified", [(0x5a, "Spawn customized")]),
    "vcustomize": ("verified", [(0x28, "*"), (0x29, "*"), (0x25, "All parts (modded)")]),
    "vmaxnb": ("verified", [(0x25, "Max out nearby cars (chrome)")]),
    "vstance": ("verified", [(0x6e, l) for l in (
        "Ride height", "Ride height front", "Ride height rear", "Camber", "Camber front", "Camber rear", "Track width",
        "Track width front", "Track width rear", "Rim size", "Rim size front", "Rim size rear", "Wheel size",
        "Wheel size front", "Wheel size rear", "Wheel width", "Wheel width front", "Wheel width rear",
        "Tail light tint (?)", "Headlight tint (?)")]),
    "weap_inv": ("runs", [(0xdc, "Give all weapons"), (0xdc, "Put moved weapons back"),
                          (0xdc, "Remove all weapons (reset owned)"), (0x2e, "Type weapon name"),
                          (0xd1, "Arm nearby peds"), (0x42, "Give weapon to guards"),
                          (0x42, "Type model name"), (0x42, "Type weapon name for guards")]),
    "typed": ("verified", [(0x2e, "Type weapon name"), (0x25, "Spawn by name (type it)"), (0x5b, "Type object name")]),
    "strip": ("verified", [(0xd2, "Strip nearest ped (30 m)"), (0xd2, "Strip nearby peds"),
                           (0xd2, "Strip everyone (loop)")]),
    "naked": ("verified", [(0x3e, "Naked (take off all clothes)")]),
    "esp": ("verified", [(0x1c, "NPC ESP"), (0x1c, "Ped model names"), (0x1c, "Vehicle names"), (0x1c, "Snap lines"),
                         (0x1c, "Box"), (0x1c, "Skeleton"), (0x1c, "Head circle")]),
    "esp_opts": ("runs", [(0x1c, "Snap line colour"), (0x1c, "Box colour"), (0x1c, "Skeleton colour"),
                          (0x1c, "Line thickness (px)"), (0x1c, "Animals too"), (0x1c, "Dead NPCs too"),
                          (0x1c, "Only NPCs on screen"), (0x1c, "Max distance (m)"),
                          (0x1c, "Lag compensation (frames)")]),
    "entedit": ("verified", [(0x4c, "Edit entity: Duplicate"), (0x4c, "Edit entity: Delete"),
                             (0x4c, "Edit entity: Teleport to it"), (0x4c, "Edit entity: Move to me"),
                             (0x4c, "Edit entity: Snap to ground (props)"), (0x4c, "Edit entity: Visible")]),
    "entedit_props": ("runs", [(0x4c, "Edit entity: Collision"), (0x4c, "Edit entity: Invincible")]),
    "vp_firstperson": ("verified", [(0xc0, "First person")]),
    "freecam": ("verified", [(0xc0, "Freecam (R3 + Left)")]),
    "menutime": ("runs", [(0x21, "Time while menu is open")]),
    "wed": ("verified", [(0x64, "*")]),
    "outfit": ("verified", [(0x16, "*")]),
    "outfit_worn": ("verified", [(0x1a, "*")]),
    "ready_outfit": ("verified", [(0x14, "*")]),
    "body_shape": ("verified", [(0x1b, "*")]),
    "entplace": ("verified", [(0x4c, "Edit entity: Manual Placement")]),
    "entattach": ("verified", [(0x4c, "Edit entity: Attachment")]),
    "entanim": ("runs", [(0x4c, "Edit entity: Animations")]),
    "entoutfit": ("runs", [(0x4c, "Edit entity: Outfit Changer")]),
    "animsync": ("verified", [(0x3f, "Sync with partner (?)")]),
    "settings34": ("verified", [(0x34, "Disable all mods"), (0x34, "Load on start"),
                                (0x34, "Open menu: left button"), (0x34, "Open menu: right button")]),
    "titlefont": ("verified", [(0x02, "*"), (0x3c, "Animations")]),
    "outfit_presets": ("verified", [(0x3e, "Slot"), (0x3e, "In this slot"), (0x3e, "Save current outfit here"),
                                    (0x3e, "Load (model, then outfit)"), (0x3e, "Random outfit"),
                                    (0x3e, "Remove tattoos"), (0x3e, "Undo last change"), (0x3e, "Presets file")]),
    "softswap": ("verified", [(0xd5, "Lucia plays as this model"), (0xd5, "Jason plays as this model"),
                              (0xd5, "Keep the model's walk & voice"), (0xd5, "Status"), (0xd5, "1."), (0xd5, "2."),
                              (0xd5, "3."), (0xd5, "Both")]),
    "lock_outfit": ("verified", [(0x13, "Lock outfit")]),
    "animal_attack": ("verified", [(0x13, "Animal attack (R2)")]),
    "opresets_nearest": ("verified", [(0x3e, "Clear this slot"), (0x3e, "Random outfit for nearest ped"),
                                      (0x3e, "Remove tattoos of nearest ped")]),
    "opresets_them": ("verified", [(0x3e, "Load this slot on them (same model)")]),
    "wardrobe_patches": ("runs", [(0x13, "Type model name"), (0x13, "Back to my character"),
                                  (0x13, "Keep weapons on model change"), (0xbe, "Ufo Abduction Cattle"), (0xbe, "Back to my character"),
                                  (0x5b, "Type object name"), (0x5b, "Type ped / animal name")]),
}

# Rows that can't be ported yet, and why. Shown as "[ ] blocked".
BLOCKED_PAGES = {}

# Runtime pages the handoff filled with invented rows (labels and coordinates
# that are not the PS5 menu's). The Xbox build now shows one "not ported to
# Xbox yet" row on each until it's rebuilt from the PS5 tables.
PLACEHOLDER = {0x02, 0x03, 0x07, 0x08, 0x0a, 0x10, 0x14, 0x18, 0x1b,
               0x34, 0x46, 0x47, 0x48, 0x69}

# Runtime pages features.c now fills from the PS5 tables (menu_set_fill),
# whatever PLACEHOLDER still says. Without a test result they show as
# "populated, not tested yet".
POPULATED = {0x0d, 0x46, 0x47, 0x64, 0x16, 0x18, 0x1a, 0x48, 0x30, 0x14, 0x1b, 0x02, 0x28, 0x29, 0x10,
             0x03, 0x07, 0x08, 0x0a}

# Runtime pages the port builds row by row where only some rows work:
# (label, kind, live). Listed like static pages.
RUNTIME_ROWS = {
    0x2d: [("Engine power", "ROW_SLIDER", True), ("Brake force", "ROW_SLIDER", True),
           ("Handbrake", "ROW_SLIDER", True), ("Grip", "ROW_SLIDER", True), ("Slide grip", "ROW_SLIDER", True),
           ("Mass", "ROW_SLIDER", True), ("Ride height", "ROW_SLIDER", True),
           ("Steering lock", "ROW_SLIDER", True), ("Top speed (%)", "ROW_SLIDER", True),
           ("Reset handling", "ROW_ACTION", True)],
    0x4c: [("Spawned entities (list)", "ROW_SUB", True), ("Edit entity: Duplicate", "ROW_ACTION", True),
           ("Edit entity: Delete", "ROW_ACTION", True), ("Edit entity: Teleport to it", "ROW_ACTION", True),
           ("Edit entity: Move to me", "ROW_ACTION", True), ("Edit entity: Place in front of me", "ROW_ACTION", True),
           ("Edit entity: Snap to ground (props)", "ROW_ACTION", True), ("Edit entity: Freeze", "ROW_TOGGLE", True),
           ("Edit entity: Collision", "ROW_TOGGLE", True), ("Edit entity: Visible", "ROW_TOGGLE", True),
           ("Edit entity: Invincible", "ROW_TOGGLE", True), ("Edit entity: Scale % (props, test)", "ROW_SLIDER", False),
           ("Edit entity: Manual Placement", "ROW_SUB", True), ("Edit entity: Attachment", "ROW_SUB", True),
           ("Edit entity: Animations", "ROW_SUB", True), ("Edit entity: Outfit Changer", "ROW_SUB", True)],
    # PS5 rows (open_menu_00153303, order 0x19c180) plus the Xbox's Settings
    # sub-pages under "Theme"; PS5 page 0xe0 (Save & load) inline.
    0x34: [("Disable all mods", "ROW_ACTION", True), ("Save settings now", "ROW_ACTION", True),
           ("Load saved settings", "ROW_ACTION", True), ("Delete saved settings", "ROW_ACTION", True),
           ("Load on start", "ROW_TOGGLE", True), ("Saved settings", "ROW_INFO", True),
           ("Open menu: left button", "ROW_LIST", True), ("Open menu: right button", "ROW_LIST", True),
           ("Language file", "ROW_TOGGLE", True), ("Language", "ROW_INFO", True)],
}
# Rows that need Xbox engine addresses (no native does what the PS5 row
# does); see docs/DEV_NOTES.md "Rows that need engine addresses".
_WDATA = ("zeroes the u16 at +0x30 of 11 records (hashes at menu 0x18aef0, plus the weapon's own via FUN_00142472 "
          "+0x10 -> +0x22c / +0x230) looked up in the game's record registry [0xc986260] (PS5 lookup 0x9fb8d0: "
          "list +4 count / +8 maps, map +0x18 buckets / +0x20 size, record +8 = hash); the Xbox registry and "
          "lookup weren't matched (no shared constants)")
BLOCKED = {
    (0x1c, "Anchor to the world"): ("binds the ESP's draw-list entries to the game's world-marker buffer (PS5 "
                                    "menu_main.c ~13540: two 0x410 frame buffers at 0xc7528f0, 32 entries of 0x20, "
                                    "count +0x400; the marker index goes into draw entry +0x30). The Xbox buffer is "
                                    "found (image+0x92d7100 + frame * 0x410, count +0x400; 0x29e32a5 reads draw entry "
                                    "+0x30 as the marker index, the draw lists image+0x92c76f0 / 0x92cf3f8 picked by "
                                    "[image+0xa210d10]), but the Xbox ESP draws on the HUD Scaleform movie (ui.c), "
                                    "not through native 0xC55C0C33D58CEC75 draw-list entries, so there is no entry to "
                                    "anchor: it needs the ESP redrawn through the game's draw lists first"),
    (0x60, "First person in vehicles (?)"): (
        "zeroes 4 ints at +0xc0 of the vehicle view-mode record (hash 0x2b95ea5e) and calls VI_SET_FIRST_PERSON. "
        "The record map is found on Xbox ([image+0xab83cc0], group count [image+0xab83cb8], same 0x110-byte "
        "groups; the game's lookup image+0x5073c20 returns the record, whose +0x98 is the active mode as on PS5, "
        "image+0x9ac740), but no Xbox code reading the +0xc0 ints was found, so writing them is unconfirmed"),
}

# Second pass over the remaining rows (non-outfit pages).
_SND = ("the player is mapped (PS5 game_2312970 on 0xd12ad40 = Xbox image+0x1d28d60 on image+0xab43450, "
        "features.c snd_play) but the page isn't rebuilt: the PS5 lists the 68 sounds of its table 0x19bf20 with "
        "names from the label builder at menu 0x150e1e and assigns the pick to one of the menu's sound slots "
        "(command at menu 0x14ee05, slot array behind FUN_0014f41e), and that slot layout and the rows that pick "
        "the slot aren't decoded")
BLOCKED.update({
    (0xc0, "FPS"): ("PS5 loader 60 FPS mode: the menu writes frame-pacing values through loader pointers (table "
                   "0x170240, only with loader flag 0x9200000834 bit 1) and CF 13 sets byte PS5 0xebbbb08 to 3 at "
                   "PS5 0x4373e5d / 0x44d2bce; no Xbox store of that byte (c6 05 .. ff next to cmp 0x3e8) was found, "
                   "and under larp the frame rate is the runtime's"),
    (0xc0, "Resolution (restart)"): ("CF 14/15 rewrite the render-scale setter PS5 0x66eadc0 (0.667 -> 0.5 / 0.333). "
                                     "Xbox has the same setter (vtable method 0x4282510, [rcx+0x90] from .rdata "
                                     "0x5fc6f48) but its stock value is -1.0 (not a fixed scale) and the DLL starts "
                                     "seconds after the title's boot, so a restart patch can't land before it runs"),
    (0xc0, "PS5 Pro preset (restart)"): ("CF 16/17 retarget 44 / 22 reads of the PS5 Pro hardware flags in the eboot; "
                                         "PS5 Pro hardware preset, no Xbox equivalent"),
    (0xc0, "Ultrawide (restart)"): ("CF 18/19 force 21:9 / 32:9 where the aspect is ~16:9 at two sites: the camera "
                                    "aspect store (PS5 0x1d6c03c = Xbox 0x51d160f, found) and the global aspect read "
                                    "PS5 0xe7a30c ([0xebbbb18]) in the postfx setup, not matched on Xbox; also a "
                                    "restart patch the DLL can't apply before the title's boot"),
    (0xc0, "Skip intro logos (restart)"): ("CF 20 rewrites the thunk PS5 0x4877f50 (to the loader 0x48767a0, called "
                                           "from 0x8de06e4 / 0x8de17c5) to set [rdi+8]=1 for hash 0x050e5fa4; no "
                                           "Xbox code has that hash or the 0x8000440 flags, and the DLL starts after "
                                           "the logos have played"),
    (0xc0, "Weather fix"): ("CF 11/12 put a 506-byte cave (PS5 0x936a400) into the weather selector (PS5 0x18e7406.., "
                            "0x191bf25) and rewrite its table walk; the Xbox weather manager is mapped (wx_base) but "
                            "the selector code at those sites wasn't matched"),
    (0xc0, "Lucia replaced by"): ("CF 9/10 add ~1.6 KB of caves (PS5 0x9369700, 0x936ac00, 0x9369b80) hooked at "
                                  "0x153c28c / 0x707c29c that swap Lucia's model/outfit records for Mandy's / Vicky's; "
                                  "the dozen game functions they call aren't mapped on Xbox"),
    (0xc0, "No clothing (restart, Down + R3)"): ("CF 21 adds ~2 KB of caves (PS5 0x9369580, 0x9369800, 0x936a000, "
                                                 "0x936a39e, 0x936ae00) hooked at 0x6038f59 / 0x707c1fb into the "
                                                 "outfit system; those outfit functions aren't mapped on Xbox"),
    (0xc0, "Close game fix"): ("CF 6 changes a flag (0x20 -> 0x01) passed to a PS5 system library call (stub "
                               "PS5 0x9366b20, from 0x69743b2); PS5 OS-specific, no Xbox equivalent"),
})
BLOCKED.update({
    (0x4c, "Edit entity: Scale % (props, test)"): (
        "no native scales an entity: the PS5 rewrites the entity's transform and swaps in a scaled copy of its "
        "physics bound (menu_main.c ~3555-3620: entity +0x38 physics instance (+0x10 non-zero), its +8 archetype "
        "copied whole (0xd0 bytes, +0x3a = 0x4000) with +0x20 pointing at a scaled copy of the bound made by "
        "FUN_00141203, which walks every bound kind's own layout (kind byte +0x10; kind 6 composite with +0x9a "
        "children) into a 0x30000 buffer; scale_0013f654 restores it). None of the Xbox entity -> physics "
        "instance -> archetype -> bound offsets or the per-kind bound layouts are confirmed from Xbox code, and "
        "a wrong guess writes game physics memory, so it stays off (the PS5 labels it test too)"),
    (0x3c, "Row icons"): (
        "the PS5 draws an icon per row from the row record's icon hash (+0x38, e.g. 0x8522c048) through 71 "
        "Loaders in 5 groups (FUN_00155a7e, group table 0x19d318 / 0x19d334) whose URLs are the PS5 loader's own "
        "'img://0/<id>' textures registered at run time (cimg, menu_00154c28.c ~3700); menu_pages.h doesn't carry "
        "the +0x38 hashes and the hash -> game texture (dictionary, name) mapping isn't in the menu's tables, so "
        "there is no img://dictionary/texture to load on Xbox"),
    (0x3c, "Blur"): (
        "the PS5 blurs a copy of the game frame behind the rows (0x92000008a0 with its render-target grab, "
        "menu_00154c28.c ~2238). On Xbox the HUD movie can't sample the 3D frame (a Scaleform BlurFilter only "
        "blurs the menu's own shapes) and no screen-blur native is identified: VI's ids differ from V's "
        "TRIGGER_SCREENBLUR_FADE_IN 0xA328A24AAA6B7FDC and the nativedb names "
        "aren't in the repo; a timecycle blur would fight Screen effects 0x23 for the one modifier slot"),
})
# Rows of the PS5 menu left out of the Xbox port: they only work through the
# PS5 loader or PS5 hardware (on Xbox, larp's own settings cover resolution,
# aspect and frame rate). Listed at the end of FEATURES.md with the reason.
REMOVED = {k: BLOCKED.pop(k) for k in [
    (0xc0, "FPS"), (0xc0, "Resolution (restart)"), (0xc0, "PS5 Pro preset (restart)"),
    (0xc0, "Ultrawide (restart)"), (0xc0, "Skip intro logos (restart)"), (0xc0, "Close game fix")]}

BLOCKED_PAGES.update({
    0x69: ("'Now playing' (station, artist, track, time) and the Controls / Stations / Songs sub-pages 200-204 / "
           "0x6c / 0x6d read the game's radio manager (PS5 [0xe0ec6c0]: station records +0x40[i], count +0x840, "
           "FUN_00148147; name = game text of [station+0x368]+8, hidden_00154346; current track 0x19fa50) when "
           "neither of the PS5's own players (AirPlay receiver, Leonida Player in the loader's helper) runs. Xbox: "
           "the manager is [image+0xab5cdf8] (GET_PLAYER_RADIO_STATION_INDEX 0x4bf4920 -> 0x4c07ea0 -> 0x17f1ff0 "
           "scans +0x40 / +0x840 like the PS5), but the station record's +0x368 info, the track record and the "
           "tune / skip calls behind the PS5's commands 0x3f aren't matched yet, and AirPlay / Leonida Player have "
           "no Xbox equivalent"),
})

# Ported rows a test can't check, and why.
UNTESTABLE = {
    (0xcd, "Infinite focus"): "charges special ability 0, which reads full (20) and nothing drains it in a test",
    (0x31, "Refill armour"): (
        "it tops up the ped's vital slots 0..5 (VI_GET_PED_VITAL_MAX / VI_SET_PED_VITAL), as the PS5 does "
        "(menu_main.c ~5151, 'refill only'); a slot exists only while armour is worn (record "
        "[comp+0x20] + slot*0x18 + 0x188, +0x10 empty = -1: 0x2b84b60, 0x4be9730, 0x4be2490), and the test "
        "player wears none: giving Body Armour 0xa4d3299c is refused by the inventory (known item, no place "
        "for it; the PS5 logs the same refusal). The self-test logs SKIP then; test by hand with armour on"),
}

# Rows features.c makes live without a plain find() call.
# Settings > Layout rows features.c finds through its ly_labels[] table.
LAYOUT_ROWS = ["Menu scale", "Menu width", "Max visible options", "Header height", "Row height", "Corner radius",
               "Anchor", "Horizontal offset", "Vertical offset", "Header images", "Link text", "Footer", "Scrollbar",
               "Version text"]
WEATHERS = ["Sunny", "Clear", "Clouds", "Overcast", "Dark overcast", "Misty", "Fog", "Drizzle", "Shower", "Rain",
            "Thunder", "Thunderstorm", "Hurricane", "Sandstorm"]


def parse_pages():
    src = open(PAGES_H).read()
    rows = {}
    for m in re.finditer(r"static row rows_([0-9a-f]+)\[\] = \{(.*?)\n\};", src, re.S):
        out = []
        for r in re.finditer(r'\{"((?:[^"\\]|\\.)*)", (ROW_\w+), (0x[0-9a-f]+)', m.group(2)):
            out.append((r.group(1).replace('\\"', '"'), r.group(2), int(r.group(3), 16)))
        rows[int(m.group(1), 16)] = out
    pages = {}
    for m in re.finditer(r'\[(0x[0-9a-f]+)\] = \{"((?:[^"\\]|\\.)*)", (rows_[0-9a-f]+|NULL), (\d+)\}(,)?( /\*.*?\*/)?', src):
        n = int(m.group(1), 16)
        pages[n] = (m.group(2), rows.get(n, []) if m.group(3) != "NULL" else None, bool(m.group(6)))
    return pages


def parse_live():
    src = "\n".join(open(os.path.join(FEATURES_DIR, f)).read() for f in sorted(os.listdir(FEATURES_DIR)) if f.endswith(".c"))
    pg = {m.group(1): int(m.group(2), 16) for m in re.finditer(r"\b(PG_\w+)(?: =|\s) *(0x[0-9a-f]+)", src)}
    live = set()
    for m in re.finditer(r'\b(?:find|menu_row)\((PG_\w+), "((?:[^"\\]|\\.)*)"\)', src):
        live.add((pg[m.group(1)], m.group(2)))
    # find() and menu_row() take the first row with that label on the page;
    # the specials name the row kind too.
    if "r.weather0" in src:
        live.update((0x1e, w, "ROW_ACTION") for w in WEATHERS)
    # Paint's "Colour" slider sits under a "Colour" heading; Stance's rows come from vp_stn_label[].
    if 'vp.col = menu_row(PG_PAINT, "Colour") + 1' in src:
        live.add((0x2a, "Colour", "ROW_SLIDER"))
    m = re.search(r"vp_stn_label\[20\] = \{(.*?)\};", src, re.S)
    if m and "vp.stn[i] = find(PG_STANCE, vp_stn_label[i])" in src:
        for lbl in re.findall(r'"((?:[^"\\]|\\.)*)"', m.group(1)):
            live.add((0x6e, lbl))
    if "cons_hashes[base_idx + e->row]" in src or "cs_give(ped, base_idx + e->row" in src:
        live.update(("ALL_ROWS", pg) for pg in (0x66, 0x67, 0x68, 0x6a))
    if "r.invisible =" in src:
        live.add((0xcf, "Invisible", "ROW_TOGGLE"))
    if "r.ws_bh =" in src:
        live.add((0xd4, "Black hole", "ROW_TOGGLE"))
    # "Zombies" is a section heading first, then the count slider under it.
    if "menu_mark_live(PG_CHAOS, r.ch_zombies)" in src:
        live.add((0xd1, "Zombies", "ROW_SLIDER"))
    if "ly_row[i] = find(PG_LAYOUT_PAGE" in src:
        for lbl in LAYOUT_ROWS:
            live.add((0x3c, lbl))
    if 'ly_anim_row = find(PG_LAYOUT_PAGE, "Animations")' in src:
        live.add((0x3c, "Animations"))
    if "r.preset[i]" in src:
        for lbl in ["Midnight 00:00", "Dawn 05:00", "Morning 08:00", "Noon 12:00",
                    "Afternoon 16:00", "Sunset 19:00", "Night 22:00"]:
            live.add((0x20, lbl))
    # View / Screen Effects / VI-Patches look rows come from vx_find_rows()'s label tables.
    if "static void vx_find_rows(void) {" in src:
        for lbl in ["No vignette", "No dark edges", "No lens flare", "No depth of field"]:
            live.add((0x61, lbl))
        for lbl in ["No Vignette", "No Dark Edges", "No lens flare", "No Bloom", "No Motion Blur",
                    "No depth of field", "Uncensored"]:
            live.add((0xc0, lbl))
    if "r.st_lucia0" in src:
        for lbl in ["Criminal profile", "Reset profile", "Max health", "Max stamina",
                    "Max melee stamina", "Max focus", "Max all"]:
            live.add((0x32, lbl))
    return live


def load_results(logs):
    res = {}
    if os.path.exists(RESULTS):
        for line in open(RESULTS):
            parts = line.rstrip("\n").split("\t")
            if len(parts) >= 3 and parts[0] != "test":
                res[parts[0]] = (parts[1], parts[2])
    for log in logs:
        for line in open(log, errors="replace"):
            m = re.search(r"selftest: (\w+) (PASS|FAIL) (.*)", line)
            if m and (m.group(1) in TESTS or m.group(1) == "weather"):  # weather is mapped in main(), not TESTS
                res[m.group(1)] = (m.group(2), m.group(3).strip())
    with open(RESULTS, "w") as f:
        f.write("test\tresult\tdetail\n")
        for k in sorted(res):
            f.write(f"{k}\t{res[k][0]}\t{res[k][1]}\n")
    return res


def main():
    pages = parse_pages()
    live = parse_live()
    for pg in (0x66, 0x67, 0x68, 0x6a):
        if ("ALL_ROWS", pg) in live and pg in pages and pages[pg][1]:
            for lbl, kind, _ in pages[pg][1]:
                if kind not in ("ROW_SECTION", "ROW_SUB"):
                    live.add((pg, lbl))
                    TESTS["consumables"][1].append((pg, lbl))
    res = load_results(sys.argv[1:])
    status = {}  # (page, label) -> (state, test)
    # The weather test picks each weather in turn and logs the state each one
    # read back: a weather is verified when its reading is unique.
    # A PASS covers every weather: a state two weathers share (THUNDER /
    # THUNDERSTORM) passes only when the game's weather type name is the pick.
    if "weather" in res and res["weather"][0] == "PASS":
        for w in WEATHERS:
            status[(0x1e, w)] = ("verified", "weather")
    elif "weather" in res:
        hashes = re.findall(r"\b[0-9a-f]{4,8}\b", res["weather"][1].split(":", 1)[-1])
        if len(hashes) == len(WEATHERS):
            for w, h in zip(WEATHERS, hashes):
                ok = hashes.count(h) == 1
                status[(0x1e, w)] = ("verified" if ok else "fails", "weather")
                if not ok:
                    res.setdefault("weather:" + w, ("FAIL", f"reads back the same state ({h}) as another weather"))
    for test, (kind, rows) in TESTS.items():
        if test not in res:
            continue
        ok = res[test][0] == "PASS"
        for key in rows:
            old = status.get(key)
            new = ("verified" if kind == "verified" else "runs") if ok else "fails"
            rank = {"fails": 3, "verified": 2, "runs": 1}
            if not old or rank[new] > rank[old[0]]:
                status[key] = (new, test)

    # Walk the page tree from the main menu so pages come in menu order.
    order, seen = [], set()

    def walk(n, depth):
        if n in seen or n not in pages:
            return
        seen.add(n)
        order.append((n, depth))
        for label, kind, target in pages[n][1] or []:
            if kind == "ROW_SUB":
                walk(target, depth + 1)

    walk(0, 0)
    for n in sorted(pages):
        if n not in seen:
            order.append((n, 0))
            seen.add(n)

    lines, totals = [], {"verified": 0, "runs": 0, "fails": 0, "ported": 0, "blocked": 0, "todo": 0}
    for n, depth in order:
        title, rows, runtime = pages[n]
        body = []
        if rows is None and n in RUNTIME_ROWS:
            for label, kind, is_live in RUNTIME_ROWS[n]:
                key, kind_s = (n, label), kind[4:].lower()
                if key in status and is_live:
                    st, test = status[key]
                    mark = "x" if st != "fails" else "~"
                    note = {"verified": f"ported, verified (`{test}`)", "runs": f"ported, runs (`{test}` checks it runs only)",
                            "fails": f"ported, **test fails** (`{test}`: {res[test][1]})"}[st]
                    totals[st] += 1
                elif is_live:
                    mark, note = "~", "ported, not tested yet"
                    totals["ported"] += 1
                elif key in BLOCKED:
                    mark, note = " ", f"blocked: {BLOCKED[key]}"
                    totals["blocked"] += 1
                else:
                    mark, note = " ", ""
                    totals["todo"] += 1
                body.append(f"- [{mark}] {label} *({kind_s})*" + (f" — {note}" if note else ""))
        elif rows is None:
            key = (n, "*")
            if key in status:
                st, test = status[key]
                if st == "verified":
                    mark, note = "x", f"runtime list populated, verified (`{test}`)"
                elif st == "runs":
                    mark, note = "x", f"runtime list populated, runs (`{test}` checks it runs only)"
                else:
                    mark, note = "~", f"runtime list populated, **test fails** (`{test}`: {res[test][1]})"
                body.append(f"- [{mark}] *(runtime-populated list)* — {note}")
                totals[st] += 1
            elif n in POPULATED:
                body.append("- [~] *(runtime-populated list)* — runtime list populated, not tested yet")
                totals["ported"] += 1
            elif n in BLOCKED_PAGES:
                body.append(f"- [ ] *(runtime list)* — blocked: {BLOCKED_PAGES[n]}")
                totals["blocked"] += 1
            elif n in PLACEHOLDER:
                body.append(f"- [ ] *(PS5 list not rebuilt yet: shows \"not ported to Xbox yet\")*")
                totals["todo"] += 1
            else:
                body.append(f"- [ ] *(list filled at run time on PS5: not ported)*")
                totals["todo"] += 1
        else:
            firsts = set()
            for label, kind, target in rows:
                first = (label not in firsts)
                firsts.add(label)
                if kind in ("ROW_SUB", "ROW_SECTION"):
                    if kind == "ROW_SECTION":
                        body.append(f"- **{label}**")
                    continue
                key = (n, label)
                kind_s = kind[4:].lower()
                is_live = (n, label, kind) in live or ((first or n == 0x32) and key in live)
                if key in status and is_live:
                    st, test = status[key]
                    if st == "verified":
                        mark, note = "x", f"ported, verified (`{test}`)"
                    elif st == "runs":
                        mark, note = "x", f"ported, runs (`{test}` checks it runs only)"
                    else:
                        detail = res.get(f"{test}:{label}", res[test])[1]
                        mark, note = "~", f"ported, **test fails** (`{test}`: {detail})"
                    totals[st] += 1
                elif is_live and key in UNTESTABLE:
                    mark, note = "~", f"ported, can't be tested: {UNTESTABLE[key]}"
                    totals["ported"] += 1
                elif is_live:
                    mark, note = "~", "ported, not tested yet"
                    totals["ported"] += 1
                elif key in BLOCKED or n in BLOCKED_PAGES:
                    mark, note = " ", f"blocked: {BLOCKED.get(key, BLOCKED_PAGES.get(n))}"
                    totals["blocked"] += 1
                else:
                    mark, note = " ", ""
                    totals["todo"] += 1
                body.append(f"- [{mark}] {label} *({kind_s})*" + (f" — {note}" if note else ""))
        # drop headings with nothing under them
        body = [b for i, b in enumerate(body)
                if not b.startswith("- **") or (i + 1 < len(body) and not body[i + 1].startswith("- **"))]
        if not body:
            continue
        hashes = "#" * min(2 + depth, 6)
        lines.append(f"\n{hashes} {title} (page 0x{n:02x})\n")
        lines.extend(body)

    total = sum(totals.values())
    done = totals["verified"] + totals["runs"]
    head = f"""# Leonida feature checklist (Xbox port)

Every row of the original Leonida v0.5b menu (PS5), in menu order, and where
the Xbox port stands. Generated by `tools/xbox/gen_checklist.py` from
`xbox/src/menu_pages.h`, `xbox/src/features/*.c` and the self-test results in
`tests/results.tsv`; don't edit by hand, rerun the script.

- `[x]` ported, and a headless self-test passed: *verified* checks the effect
  with the game's own getters; *runs* only checks the row runs without
  breaking the game
- `[~]` ported but not tested yet, or its test fails
- `[ ]` not ported (the row says "not ported yet" in the menu); *blocked*
  ones say what's missing

Section headings and sub-menu links aren't listed. Pages the PS5 menu fills
at run time (vehicle and model lists, places, ...) count as one item each.

**Totals:** {total} items. {totals['verified']} verified, {totals['runs']} run-tested,
{totals['fails']} with a failing test, {totals['ported']} ported but untested,
{totals['blocked']} blocked (reason given), {totals['todo']} not ported yet. ({done} of {total} done, {100 * done // max(total, 1)}%.)
"""
    lines.append("\n## Left out of the Xbox port (PS5-only)\n")
    for (n, label), why in REMOVED.items():
        lines.append(f"- {label} (page 0x{n:02x}) — {why}")
    open(OUT, "w").write(head + "\n".join(lines) + "\n")
    print(f"wrote {os.path.relpath(OUT, ROOT)}: {totals}")


if __name__ == "__main__":
    main()
