do
local itm
local retartnow = function()
	rtcmem.write32(0, 501)
	table.insert(topub, {dat.clntid..'/ip', wifi.sta.getip(),0})
	dofile 'mqttpub.lua'
	tmr.create():alarm(1500, 0, function() node.restart() end)
end

--print('analise:', #btbl)
if btbl and #btbl ~= 0 then
	while #btbl ~= 0 do
		itm = table.remove(btbl)
        local ltop = string.match(itm[1],"./(%w+)$") 


        if ltop == 'ide' then
            retartnow()
        end 
        if ltop == 'restart' then 
            dofile('savedata.lua'); 
            tmr.create():alarm(500, 0, function() node.restart() end)
        end 
	end
	brbl = nil
end
end
