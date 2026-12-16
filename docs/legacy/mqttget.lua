do
m:close()
local conbr
conbr = function(getmq)
    if wifi.sta.status() == 5 then
        getmq:stop()
        getmq:unregister()
        getmq = nil
		m:connect(dat.brok, 1883, false, function(con)
            dat.broker = true
			print("Connected to Broker")
            m:subscribe({[dat.nodetopic..'/ide']=0,[dat.nodetopic..'/restart']=0}, function(conn)
                print("Subscribed.")
            end)
            m:publish(dat.nodetopic..'/state', "ON", 2, 1)
			conbr = nil
        end,
        function(con, reason)
            dat.mqtt_fails = dat.mqtt_fails + 1
            if dat.mqtt_fails >= 10 then 
                rtcmem.write32(0, 0)
                node.restart() 
            end
			print('Fail mqtt! reason:', reason)
            dofile('mqttget.lua')
        end)
    else
        print("Wating for WiFi")
    end
end

tmr.create():alarm(1000, 1, function(t)
    conbr(t)
end)
end
