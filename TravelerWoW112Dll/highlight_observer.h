#pragma once

static const char* kHighlightLua = R"lua(
if Traveler112HighlightReady~=2 then
 if Traveler112HighlightHide then Traveler112HighlightHide() end
 local icons={}
 function Traveler112HighlightHide()
  for _,frame in pairs(icons) do frame:Hide() end
  Traveler112HighlightVisible=0
 end
 function Traveler112HighlightBegin()
  Traveler112HighlightHide()
 end
 function Traveler112HighlightProject(guid,index,u,v)
  if type(u)~='number' or type(v)~='number' or u~=u or v~=v or u<0 or u>1 or v<0 or v>1 then return end
  local frame=icons[guid]
  if not frame then
   for old,candidate in pairs(icons) do
    if not candidate:IsShown() then icons[old]=nil; frame=candidate; break end
   end
   if not frame then
    frame=CreateFrame('Frame',nil,WorldFrame)
    frame:SetFrameStrata('HIGH')
    frame:SetWidth(28) frame:SetHeight(28)
    frame:EnableMouse(false)
    frame.texture=frame:CreateTexture(nil,'OVERLAY')
    frame.texture:SetAllPoints(frame)
    frame.texture:SetTexture('Interface\\TargetingFrame\\UI-RaidTargetingIcons')
   end
   icons[guid]=frame
  end
  local column=math.mod(index-1,4)
  local row=math.floor((index-1)/4)
  frame.texture:SetTexCoord(column/4,(column+1)/4,row/4,(row+1)/4)
  frame:ClearAllPoints()
  frame:SetPoint('CENTER',WorldFrame,'BOTTOMLEFT',u*WorldFrame:GetWidth(),v*WorldFrame:GetHeight())
  frame:Show()
  if frame:IsVisible() then Traveler112HighlightVisible=Traveler112HighlightVisible+1 end
 end
 Traveler112HighlightVisible=0
 Traveler112HighlightReady=2
end
)lua";
