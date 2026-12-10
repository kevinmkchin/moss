-- moss: the command line's colors as moss's settings say (Settings > Terminal > "Color the command as you type" and the
-- rows under it; settings.txt `input_colors`, `input_color_unknown`, `input_color_commands`, `input_color_flags`,
-- `input_color_symbols`, each "off" to turn it off). Before each prompt line it reads settings.txt and changes clink's
-- settings only where they differ: a group turned off gets the terminal's own text color ("default"), one turned on again
-- gets moss's color back, but only if moss had turned it off (a color set by hand with `clink set` stays). Headless and
-- test runs (MOSS_EPHEMERAL) leave clink's settings as they are.
-- Shipped next to moss.exe and loaded through CLINK_PATH (not seeded into ~\.moss), so every moss has the current one.

-- moss's colors (shell\clink\clink_settings; color.cmd is clink's own), what a group gets back
local groups = {
    { key = "input_color_unknown",  colors = { ["color.unrecognized"] = "bright red" } },
    { key = "input_color_commands", colors = { ["color.executable"] = "bold bright blue", ["color.argmatcher"] = "bold bright green",
                                               ["color.doskey"] = "bold bright cyan", ["color.cmd"] = "bold" } },
    { key = "input_color_flags",    colors = { ["color.flag"] = "cyan" } },
    { key = "input_color_symbols",  colors = { ["color.cmdredir"] = "yellow", ["color.cmdsep"] = "magenta" } },
}

local function read_settings()
    local off = {}
    local h = io.open((os.getenv("USERPROFILE") or "") .. "\\.moss\\settings.txt", "r")
    if not h then return off end
    for line in h:lines() do
        local key, value = line:match("^%s*([%w_]+)%s*=%s*(.-)%s*$")
        if key and value:lower() == "off" then off[key] = true end
    end
    h:close()
    return off
end

local function apply()
    if os.getenv("MOSS_EPHEMERAL") then return end
    local off = read_settings()
    local all = not off["input_colors"]
    if settings.get("clink.colorize_input") ~= all then settings.set("clink.colorize_input", all) end
    if not all then return end
    for _, g in ipairs(groups) do
        for name, color in pairs(g.colors) do
            local now = (settings.get(name, true) or ""):lower()
            if off[g.key] and now ~= "default" then settings.set(name, "default")
            elseif not off[g.key] and now == "default" then settings.set(name, color) end
        end
    end
end

clink.onbeginedit(apply)
