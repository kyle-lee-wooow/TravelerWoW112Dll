"""Run the actual projection UI Lua with a simulated WorldFrame."""
from pathlib import Path
import unittest
from lupa.lua51 import LuaRuntime


class HighlightTests(unittest.TestCase):
    def setUp(self):
        self.lua = LuaRuntime()
        self.lua.execute('''
        frames={}
        WorldFrame={GetWidth=function() return 1920 end,GetHeight=function() return 1080 end}
        function CreateFrame()
          local f={shown=false}
          function f:SetFrameStrata() end
          function f:SetWidth() end
          function f:SetHeight() end
          function f:EnableMouse() end
          function f:IsShown() return self.shown end
          function f:IsVisible() return self.shown end
          function f:Show() self.shown=true end
          function f:Hide() self.shown=false end
          function f:ClearAllPoints() end
          function f:SetPoint(anchor,parent,origin,x,y) self.x=x self.y=y end
          function f:CreateTexture()
            local t={}
            function t:SetAllPoints() end
            function t:SetTexture() end
            function t:SetTexCoord(a,b,c,d) self.coords={a,b,c,d} end
            return t
          end
          table.insert(frames,f)
          return f
        end
        ''')
        source = (Path(__file__).parent/'TravelerWoW112Dll/highlight_observer.h').read_text(encoding='utf-8')
        self.lua.execute(source.split('R"lua(',1)[1].split(')lua"',1)[0])
        self.g = self.lua.globals()

    def test_screen_position_and_atlas_without_nameplates(self):
        self.g.Traveler112HighlightBegin()
        self.g.Traveler112HighlightProject('123',8,.5,.75)
        frame = self.g.frames[1]
        self.assertEqual((frame.x,frame.y),(960,810))
        self.assertEqual([frame.texture.coords[i] for i in range(1,5)],[.75,1,.25,.5])
        self.assertEqual(self.g.Traveler112HighlightVisible,1)

    def test_removed_guids_hide_and_frames_are_reused(self):
        for i in range(100):
            self.g.Traveler112HighlightBegin()
            self.g.Traveler112HighlightProject(str(i),1,.5,.5)
        self.assertEqual(len(self.g.frames),1)
        self.g.Traveler112HighlightHide()
        self.assertFalse(self.g.frames[1].shown)
        self.assertEqual(self.g.Traveler112HighlightVisible,0)

    def test_multiple_marks_and_camera_update(self):
        self.g.Traveler112HighlightBegin()
        self.g.Traveler112HighlightProject('1',1,.1,.2)
        self.g.Traveler112HighlightProject('2',2,.8,.9)
        self.assertEqual(self.g.Traveler112HighlightVisible,2)
        self.g.Traveler112HighlightBegin()
        self.g.Traveler112HighlightProject('1',1,.3,.4)
        self.assertEqual(self.g.Traveler112HighlightVisible,1)
        self.assertEqual((self.g.frames[1].x,self.g.frames[1].y),(576,432))

    def test_offscreen_and_nonfinite_positions_hidden(self):
        self.g.Traveler112HighlightBegin()
        for u,v in [(-1,.5),(2,.5),(.5,float('nan')),(.5,float('inf'))]:
            self.g.Traveler112HighlightProject('1',1,u,v)
        self.assertEqual(self.g.Traveler112HighlightVisible,0)
        self.assertEqual(len(self.g.frames),0)


if __name__=='__main__': unittest.main()
