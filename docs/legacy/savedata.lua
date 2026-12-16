do
    lst = file.open("list.lua", "w")
    if lst then
        local line
        lst:write("flat7.tick_count="..flat7.tick_count..'\n')
        lst:write("flat8.tick_count="..flat8.tick_count..'\n')
    end
    lst:close(); lst = nil
    file.remove("data.lua")
    file.rename("list.lua", "data.lua")
end
