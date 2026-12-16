local runfile = "setglobals.lua"
if rtcmem.read32(0) == 501 then
	print("Start Server!")
	rtcmem.write32(0, 0)
	dofile("ide.lua")
else
	print("Try Run: "..runfile)
	tmr.create():alarm(5000, 0, function()
		if file.exists(runfile) then
			dofile(runfile)
		else
			print("No "..runfile.. "! Start IDE")
			rtcmem.write32(0, 501)
			node.restart()
		end
	end)
end
