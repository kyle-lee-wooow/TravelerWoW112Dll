"""Test the real GUID-cast Lua dispatch chunk with client API substitutes."""
import json
from pathlib import Path
import re
import unittest
from lupa.lua51 import LuaRuntime


class GuidCastTests(unittest.TestCase):
    def setUp(self):
        self.lua = LuaRuntime()
        self.lua.execute('''
        canAttack=true dead=false casts=0 begins=0
        function UnitCanAttack() return canAttack end
        function UnitIsDead() return dead end
        function Traveler112BeginCast(s) begins=begins+1 end
        function CastSpellByName(s) casts=casts+1; spell=s end
        ''')
        cpp = (Path(__file__).parent/'TravelerWoW112Dll/cast_guid.h').read_text(encoding='utf-8')
        builder = cpp.split('const std::string script =',1)[1].split('if (HealingUnitGuid',1)[0]
        parts = re.findall(r'"(?:\\.|[^"\\])*"|QuoteHealingLua\(spell\)',builder)
        self.script = ''.join(json.dumps('Exorcism') if p.startswith('QuoteHealingLua') else json.loads(p) for p in parts)
        self.g = self.lua.globals()

    def test_hostile_dispatch(self):
        self.lua.execute(self.script)
        self.assertEqual(self.g.Traveler112GuidCastDispatch,1)
        self.assertEqual(self.g.casts,1)
        self.assertEqual(self.g.spell,'Exorcism')

    def test_dead_or_unattackable_never_casts(self):
        for can_attack,dead in [(False,False),(True,True)]:
            self.g.canAttack=can_attack
            self.g.dead=dead
            self.lua.execute(self.script)
            self.assertEqual(self.g.Traveler112GuidCastDispatch,-1)
            self.assertEqual(self.g.casts,0)

    def test_lua_rejection_does_not_report_success(self):
        self.lua.execute("function CastSpellByName() error('blocked') end")
        self.lua.execute(self.script)
        self.assertEqual(self.g.Traveler112GuidCastDispatch,-2)


if __name__=='__main__': unittest.main()
