#pragma once

static const char* kGuildObserverLua = R"lua(
if not Traveler112GuildFrame then
 local frame=CreateFrame('Frame')
 local seq=0
 local guild=GetGuildInfo('player')
 local player=UnitName('player')
 local snapshot='{"ok":true,"seq":0,"rows":[]}'

 local function quote(value)
  local escaped=string.gsub(tostring(value or ''), '[%z\1-\31\\"]', function(c)
   return string.format('\\u%04x',string.byte(c))
  end)
  return '"'..escaped..'"'
 end

 local function empty()
  snapshot='{"ok":true,"seq":'..seq..',"rows":[]}'
 end

 local function checkGuild()
  local current=GetGuildInfo('player')
  local currentPlayer=UnitName('player')
  if guild~=current or player~=currentPlayer then
   guild=current
   player=currentPlayer
   seq=seq+1
   empty()
  end
  return current
 end

 local function collect()
  if not checkGuild() then empty() return end
  local rows={}
  local bytes=0
  for i=1,GetNumGuildMembers(1) do
   local name,rank,rankIndex,level,class,zone,note,officerNote,online,status,classFileName=GetGuildRosterInfo(i)
   if name then
    local row='{"name":'..quote(name)..',"rank":'..quote(rank)..',"level":'..(tonumber(level) or 0)..
     ',"class":'..quote(class)..',"zone":'..quote(zone)..',"note":'..quote(note)..
     ',"online":'..tostring(online==true or online==1)..',"classFileName":'..quote(classFileName)..'}'
    bytes=bytes+string.len(row)+1
    if bytes>250000 then error('guild roster exceeds pipe response limit') end
    table.insert(rows,row)
   end
  end
  snapshot='{"ok":true,"seq":'..seq..',"rows":['..table.concat(rows,',')..']}'
 end

 frame:Hide()
 frame:RegisterEvent('GUILD_ROSTER_UPDATE')
 frame:RegisterEvent('PLAYER_GUILD_UPDATE')
 frame:SetScript('OnEvent',function()
  if event=='GUILD_ROSTER_UPDATE' then
   seq=seq+1
   local ok,message=pcall(collect)
   if not ok then snapshot='{"ok":false,"seq":'..seq..',"error":'..quote(message)..'}' end
  else
   checkGuild()
  end
 end)

 function Traveler112GuildRead()
  checkGuild()
  Traveler112GuildResult=snapshot
 end

 function Traveler112GuildRefresh()
  if not checkGuild() then
   Traveler112GuildResult='{"ok":false,"error":"player is not in a guild"}'
   return
  end
  local ok,message=pcall(GuildRoster)
  if ok then
   Traveler112GuildResult='{"ok":true}'
  else
   Traveler112GuildResult='{"ok":false,"error":'..quote(message)..'}'
  end
 end

 Traveler112GuildFrame=frame
end
Traveler112GuildReady=1
)lua";
