"""Developer event tests; requires lupa."""
from pathlib import Path
import unittest
from lupa import LuaRuntime


class LootTests(unittest.TestCase):
    def setUp(self):
        self.lua = LuaRuntime()
        self.lua.execute('''
        slots=2 calls=0 closed=0
        function CreateFrame() return {SetScript=function(s,k,v) s[k]=v end,RegisterEvent=function() end} end
        function GetNumLootItems() return slots end
        function LootSlot(i) calls=calls+1 end
        function CloseLoot() closed=closed+1 end
        ''')
        source=(Path(__file__).parent/'TravelerWoW112Dll'/'loot_observer.h').read_text()
        self.lua.execute(source.split('R"lua(',1)[1].split(')lua"',1)[0])
        self.g=self.lua.globals()

    def event(self, name):
        self.g.event=name
        self.g.Traveler112LootFrame.OnEvent()

    def test_manual_window_untouched(self):
        self.event('LOOT_OPENED')
        self.assertEqual(self.g.calls,0)

    def test_pass_switch_and_death(self):
        self.g.TravelerLootPass('on', 6, 100)
        self.assertEqual(self.g.Traveler112LootPassRequest,1)
        self.assertEqual(self.g.Traveler112LootPassRadius,6)
        self.g.Traveler112LootPass=1
        self.event('PLAYER_DEAD')
        self.assertEqual(self.g.Traveler112LootPass,0)
        self.assertEqual(self.g.Traveler112LootPassRequest,2)

    def test_binding_confirmation_is_reported(self):
        self.g.Traveler112LootActive=1
        self.event('LOOT_BIND_CONFIRM')
        self.assertEqual(self.g.Traveler112LootFailure,'bind_confirmation_required')

    def test_batch_loots_once_then_waits(self):
        self.g.TravelerLoot('all')
        self.assertEqual(self.g.Traveler112LootRequest,2)
        self.g.Traveler112LootActive=1
        self.event('LOOT_OPENED')
        self.assertEqual(self.g.calls,2)
        self.assertEqual(self.g.closed,0)
        self.g.slots=0
        self.event('LOOT_SLOT_CLEARED')
        self.assertEqual(self.g.closed,1)
        self.event('LOOT_CLOSED')
        self.assertEqual(self.g.Traveler112LootState,3)

    def test_stop_and_world_reset(self):
        self.g.TravelerLoot('stop')
        self.assertEqual(self.g.Traveler112LootRequest,3)
        self.event('PLAYER_ENTERING_WORLD')
        self.assertEqual(self.g.Traveler112LootActive,0)
        self.assertEqual(self.g.Traveler112LootRequest,0)

    def test_empty_slots_complete_without_closed_event(self):
        self.g.Traveler112LootActive=1
        self.g.Traveler112LootPass=1
        self.event('LOOT_OPENED')
        self.assertEqual(self.g.Traveler112LootState,2)
        self.g.slots=0
        self.event('LOOT_SLOT_CLEARED')
        self.assertEqual(self.g.Traveler112LootComplete,1)
        self.assertEqual(self.g.Traveler112LootState,3)
        self.assertEqual(self.g.closed,1)
        self.event('LOOT_SLOT_CLEARED')
        self.assertEqual(self.g.closed,1)

    def test_already_empty_open_completes_without_closed_event(self):
        self.g.Traveler112LootActive=1
        self.g.slots=0
        self.event('LOOT_OPENED')
        self.assertEqual(self.g.Traveler112LootComplete,1)
        self.assertEqual(self.g.Traveler112LootState,3)
        self.assertEqual(self.g.closed,1)

    def test_configurable_request_and_legacy_defaults(self):
        self.g.TravelerLoot('all',100,40,8)
        self.assertEqual(self.g.Traveler112LootInterval,100)
        self.assertEqual(self.g.Traveler112LootLimit,40)
        self.assertEqual(self.g.Traveler112LootRadius,8)
        self.assertEqual(self.g.Traveler112LootContinue,1)
        self.g.TravelerLoot('all')
        self.assertEqual(self.g.Traveler112LootInterval,200)
        self.assertEqual(self.g.Traveler112LootLimit,20)
        self.assertEqual(self.g.Traveler112LootContinue,0)

    def test_invalid_parameters_do_not_publish_request(self):
        for args in [('all',0,40,8),('all',100,0,8),('all',100,40,float('nan')),
                     ('all',100.5,40,8),('all',100,40.5,8),('one',100,40,8)]:
            with self.assertRaises(Exception): self.g.TravelerLoot(*args)
            self.assertEqual(self.g.Traveler112LootRequest,0)

    def test_closing_window_does_not_imply_success(self):
        self.g.Traveler112LootActive=1
        self.g.Traveler112LootComplete=0
        self.event('LOOT_OPENED')
        self.event('LOOT_CLOSED')
        self.assertEqual(self.g.Traveler112LootComplete,0)

    def test_inventory_full_is_reported(self):
        self.g.Traveler112LootActive=1
        self.g.ERR_INV_FULL='Bag full'
        self.g.arg1='Bag full'
        self.event('UI_ERROR_MESSAGE')
        self.assertEqual(self.g.Traveler112LootFailure,'inventory_full')


if __name__=='__main__': unittest.main()
