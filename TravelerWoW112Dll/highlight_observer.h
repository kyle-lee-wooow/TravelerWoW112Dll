#pragma once

static const char* kHighlightLua = R"lua(
if not Traveler112HighlightReady then
 local plates={} local icons={}
 function Traveler112HighlightHide()
  for _,icon in pairs(icons) do icon:Hide() end
 end
 function Traveler112HighlightScan()
  Traveler112HighlightHide()
  for i=1,table.getn(plates) do setglobal('Traveler112HighlightPtr'..i,nil) end
  plates={}
  local children={WorldFrame:GetChildren()}
  for _,frame in ipairs(children) do
   if frame:IsShown() then
    local regions={frame:GetRegions()}
    local plate=false
    for _,region in ipairs(regions) do
     if region:GetObjectType()=='Texture' and region:GetTexture()=='Interface\\Tooltips\\Nameplate-Border' then
      plate=true break
     end
    end
    if plate and table.getn(plates)<128 then
     table.insert(plates,frame)
     setglobal('Traveler112HighlightPtr'..table.getn(plates),rawget(frame,0))
    end
   end
  end
  Traveler112HighlightCount=table.getn(plates)
 end
 function Traveler112HighlightAttach(index,iconIndex)
  local frame=plates[index]
  if not frame then return end
  local texture=icons[frame]
  if not texture then
   texture=frame:CreateTexture(nil,'OVERLAY')
   texture:SetWidth(28) texture:SetHeight(28)
   texture:SetPoint('BOTTOM',frame,'TOP',0,6)
   texture:SetTexture('Interface\\TargetingFrame\\UI-RaidTargetingIcons')
   icons[frame]=texture
  end
  local column=math.mod(iconIndex-1,4)
  local row=math.floor((iconIndex-1)/4)
  texture:SetTexCoord(column/4,(column+1)/4,row/4,(row+1)/4)
  texture:Show()
 end
 Traveler112HighlightReady=1
end
)lua";
