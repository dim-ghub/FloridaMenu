-- Example Florida Lua script.
-- Drop any .lua file into <mods_dir>/florida_scripts/ and click
-- "Misc Menu -> Scripts (Lua) -> Reload all scripts" to hot-reload live.

florida.log("hello_florida.lua loaded on Florida " .. florida.version)

local low_grav_hop = false

florida.add_section("Example Script")

florida.add_action("Log player position", function()
    local ped = florida.player()
    if not ped then
        florida.notify("No player ped")
        return
    end
    local x, y, z = florida.coords(ped)
    local msg = string.format("Pos: %.1f, %.1f, %.1f (hdg %.0f)", x, y, z, florida.heading(ped))
    florida.log(msg)
    florida.notify(msg)
end)

florida.add_action("Set clock to noon", function()
    florida.native("SET_CLOCK_TIME", 12, 0, 0, 0)
    florida.notify("Clock set to 12:00")
end)

florida.add_toggle("Auto-heal every 2 seconds", false, function(on)
    low_grav_hop = on
    florida.notify(on and "Auto-heal ON" or "Auto-heal OFF")
end)

florida.on_tick(function(ticks)
    if not low_grav_hop or (ticks % 120) ~= 0 then return end
    local ped = florida.player()
    if ped and florida.exists(ped) then
        local max_hp = florida.native("GET_ENTITY_MAX_HEALTH", ped)
        if max_hp > 0 then
            florida.native("SET_ENTITY_HEALTH", ped, max_hp, 0, 0)
        end
    end
end)
