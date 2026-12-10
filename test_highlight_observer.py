"""Exercise actual highlight Lua against a simulated nameplate UI."""
from pathlib import Path
import unittest
from lupa.lua51 import LuaRuntime


class HighlightTests(unittest.TestCase):
    def setUp(self):
        self.lua = LuaRuntime()
        self.lua.execute(r'''
        function setglobal(k,v) _G[k]=v end
        textures={}
        function plate(pointer)
          return {
            [0]=pointer, visible=true,
            IsShown=function(self) return self.visible end,
            GetRegions=function() return {
              GetObjectType=function() return 'Texture' end,
              GetTexture=function() return 'Interface\\Tooltips\\Nameplate-Border' end
            } end,
            CreateTexture=function(self)
              local t={visible=false}
              function t:SetWidth() end
              function t:SetHeight() end
              function t:SetPoint() end
              function t:SetTexture() end
              function t:SetTexCoord(a,b,c,d) self.coords={a,b,c,d} end
              function t:Show() self.visible=true end
              function t:Hide() self.visible=false end
              table.insert(textures,t)
              return t
            end
          }
        end
        first=plate(101) second=plate(202)
        WorldFrame={GetChildren=function() return first,second end}
        ''')
        source = (Path(__file__).parent / 'TravelerWoW112Dll/highlight_observer.h').read_text(encoding='utf-8')
        self.lua.execute(source.split('R"lua(', 1)[1].split(')lua"', 1)[0])
        self.g = self.lua.globals()

    def test_scan_exports_native_identity_and_skull_atlas(self):
        self.g.Traveler112HighlightScan()
        self.assertEqual(self.g.Traveler112HighlightCount, 2)
        self.assertEqual(self.g.Traveler112HighlightPtr1, 101)
        self.g.Traveler112HighlightAttach(1, 8)
        texture = self.g.textures[1]
        self.assertTrue(texture.visible)
        self.assertEqual([texture.coords[i] for i in range(1, 5)], [.75, 1, .25, .5])

    def test_recycled_and_hidden_plates_do_not_keep_old_marker(self):
        self.g.Traveler112HighlightScan()
        self.g.Traveler112HighlightAttach(1, 1)
        self.g.first[0] = 303
        self.g.Traveler112HighlightScan()
        self.assertFalse(self.g.textures[1].visible)
        self.assertEqual(self.g.Traveler112HighlightPtr1, 303)
        self.g.first.visible = False
        self.g.second.visible = False
        self.g.Traveler112HighlightScan()
        self.assertEqual(self.g.Traveler112HighlightCount, 0)
        self.assertIsNone(self.g.Traveler112HighlightPtr1)

    def test_clear_and_repeated_attach_reuse_texture(self):
        self.g.Traveler112HighlightScan()
        self.g.Traveler112HighlightAttach(1, 1)
        self.g.Traveler112HighlightAttach(1, 2)
        self.assertEqual(len(self.g.textures), 1)
        self.g.Traveler112HighlightHide()
        self.assertFalse(self.g.textures[1].visible)


if __name__ == '__main__':
    unittest.main()
