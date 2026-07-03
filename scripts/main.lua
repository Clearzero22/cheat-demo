function on_command(cmd)
    if cmd == "god" then
        WriteInt(HP_ADDR, 999999)
        WriteInt(AMMO_ADDR, 9999)
        WriteFloat(SPEED_ADDR, 3.0)

    elseif cmd == "ammo" then
        WriteInt(AMMO_ADDR, 999)

    elseif cmd == "speed" then
        local cur = ReadFloat(SPEED_ADDR)
        if cur < 1.5 then WriteFloat(SPEED_ADDR, 3.0) else WriteFloat(SPEED_ADDR, 1.0) end

    elseif cmd == "teleport" then
        WriteInt(POS_X_ADDR, 500)
        WriteInt(POS_Y_ADDR, 300)

    elseif cmd == "show_status" then
        -- values are visible on window title, no extra action needed
    end
end

function on_tick()
    local hp = ReadInt(HP_ADDR)
    if hp < 50000 then
        WriteInt(HP_ADDR, 999999)
    end
end
