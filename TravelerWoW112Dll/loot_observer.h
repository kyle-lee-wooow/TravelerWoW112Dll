#pragma once

// No native callback is retained by Lua. Requests are polled on the game thread.
static const char* kNearbyLootLua = R"lua(
if not Traveler112LootFrame then
 local f=CreateFrame('Frame')
 Traveler112LootFrame=f
 Traveler112LootRequest=0
 Traveler112LootState=0
 Traveler112LootActive=0
 Traveler112LootItems=0
 Traveler112LootPass=0
 Traveler112LootPassRequest=0
 function TravelerLootPass(mode,radius,interval)
  if mode=='off' then Traveler112LootPassRequest=2 return end
  radius=radius or 4.5 interval=interval or 100
  if mode~='on' or type(radius)~='number' or radius~=radius or radius<0.5 or radius>40
   or type(interval)~='number' or interval~=math.floor(interval) or interval<50 or interval>5000 then
   error('Usage: TravelerLootPass("on", radius 0.5-40, interval 50-5000ms) / "off"')
  end
  Traveler112LootPassRadius=radius Traveler112LootPassInterval=interval Traveler112LootPassRequest=1
 end
 if LootFrame and not Traveler112LootHideHook then
  Traveler112LootHideHook=1
  local old=LootFrame:GetScript('OnShow')
  local oldHide=LootFrame:GetScript('OnHide')
  LootFrame:SetScript('OnHide',function()
   if Traveler112LootPass==1 and Traveler112LootActive==1 then return end
   if oldHide then oldHide() end
  end)
  LootFrame:SetScript('OnShow',function()
   if Traveler112LootPass==1 and Traveler112LootActive==1 then this:Hide()
   elseif old then old() end
  end)
 end
 local function finishEmptyLoot()
  if Traveler112LootComplete==1 then return end
  -- Completion is established by the empty slots, not a UI close callback.
  Traveler112LootItems=0 Traveler112LootComplete=1 Traveler112LootState=3
  CloseLoot()
 end
 function TravelerLoot(mode,interval,maxCount,radius)
  if interval~=nil or maxCount~=nil or radius~=nil then
   if mode~='all' or type(interval)~='number' or interval~=math.floor(interval) or interval<50 or interval>5000
    or type(maxCount)~='number' or maxCount~=math.floor(maxCount) or maxCount<1 or maxCount>200
    or type(radius)~='number' or radius~=radius or radius<0.5 or radius>40 then
    error('Usage: TravelerLoot("all", interval 50-5000ms, count 1-200, radius 0.5-40)')
   end
  end
  Traveler112LootInterval=interval or 200
  Traveler112LootLimit=maxCount or 20
  Traveler112LootRadius=radius or 4.5
  Traveler112LootContinue=interval~=nil and 1 or 0
  if mode=='stop' then Traveler112LootRequest=3
  elseif mode=='all' then Traveler112LootRequest=2
  elseif mode==nil or mode=='one' then Traveler112LootRequest=1
  else error('Usage: TravelerLoot("all" / "one" / "stop")') end
 end
 f:SetScript('OnEvent',function()
  if event=='PLAYER_ENTERING_WORLD' or event=='PLAYER_DEAD' then
   Traveler112LootPassRequest=2 Traveler112LootPass=0
   Traveler112LootRequest=0 Traveler112LootActive=0 Traveler112LootState=0
  elseif event=='LOOT_BIND_CONFIRM' and Traveler112LootActive==1 then
   Traveler112LootFailure='bind_confirmation_required'
  elseif event=='LOOT_OPENED' and Traveler112LootActive==1 then
   if Traveler112LootPass==1 and LootFrame then LootFrame:Hide() end
   Traveler112LootState=2
   Traveler112LootItems=GetNumLootItems() or 0
   -- One pass per window. Locked/full/confirmation slots are never spammed.
   for i=Traveler112LootItems,1,-1 do LootSlot(i) end
   if (GetNumLootItems() or 0)==0 then finishEmptyLoot() end
  elseif event=='LOOT_SLOT_CLEARED' and Traveler112LootActive==1 then
   Traveler112LootItems=GetNumLootItems() or 0
   if Traveler112LootItems==0 then finishEmptyLoot() end
  elseif event=='UI_ERROR_MESSAGE' and Traveler112LootActive==1 then
   if arg1==ERR_INV_FULL then Traveler112LootFailure='inventory_full'
   elseif arg1==ERR_TOO_FAR_TO_INTERACT or arg1==ERR_OUT_OF_RANGE then Traveler112LootFailure='out_of_range'
   else Traveler112LootFailure='game_error' end
  elseif event=='LOOT_CLOSED' and Traveler112LootActive==1 then
   Traveler112LootState=3 Traveler112LootItems=0
  end
 end)
 f:RegisterEvent('LOOT_OPENED')
 f:RegisterEvent('LOOT_SLOT_CLEARED')
 f:RegisterEvent('LOOT_CLOSED')
 f:RegisterEvent('PLAYER_ENTERING_WORLD')
 f:RegisterEvent('UI_ERROR_MESSAGE')
 f:RegisterEvent('PLAYER_DEAD')
 f:RegisterEvent('LOOT_BIND_CONFIRM')
 Traveler112LootReady=1
end
)lua";
