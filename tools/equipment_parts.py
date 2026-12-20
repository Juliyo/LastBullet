"""Parts from the artist's FBX library. Dimensions and sockets use metres.

FBX names are distinct from the English labels used in the game. Socket
translations come from the bind pose, not from centred bounding boxes.
Tuple positions below are explicit (forward, left, up) overrides for loose
parts such as an optic. None skips a separate decal or transparent lens.
"""

# file, texture stems (one per FBX section), socket, optional movable group
PIECES = {
    'Gloves': [('SK_Military_TacticalGloves_M', 'TacticalGloves')],
    'Pistol': [
        ('SK_PistolSuppressed_01_Main', 'PistolSuppressed_01_Main_A'),
        ('SM_PistolSuppressed_01_Slide_A', 'PistolSuppressed_01_Slide_A', 'weapon_slide', 'slide'),
        ('SM_PistolSuppressed_01_ReceiverUpper_A', 'PistolSuppressed_01_UpperReceiver_A', 'UpperReciever'),
        ('SM_PistolSuppressed_01_Mag_A', 'PistolSuppressed_01_Mag_A', 'weapon_mag', 'mag'),
    ],
    'Rifle': [
        ('SK_AssaultRifle_01', 'AssaultRifle_01_Main_A'),
        ('SM_AssaultRifle_01_Barrel_A', 'AssaultRifle_01_Barrel_A', 'Barrel'),
        ('SM_AssaultRifle_01_DustCover_A', 'AssaultRifle_01_DustCover_A', 'DustCover'),
        ('SM_AssaultRifle_01_Grip_A', 'AssaultRifle_01_Grip_A', 'Grip'),
        ('SM_AssaultRifle_01_Handguard_A', 'AssaultRifle_01_FrontGrip_A', 'Handguard'),
        ('SM_AssaultRifle_01_Mag_A', 'AssaultRifle_01_Mag_A', 'weapon_mag', 'mag'),
        ('SM_AssaultRifle_01_Stock_A', 'AssaultRifle_01_Stock_A', 'Stock'),
        ('SM_RedDotSight_01_A', ('RedDotSight_01_A', None), (.112, 0, .113)),
    ],
    'Sniper': [
        ('SK_Sniper_01', 'Sniper_01_Main_A'),
        ('SM_Sniper_01_Barrel_A', 'Sniper_01_Barrel_A', 'Barrel'),
        ('SM_Sniper_01_Mag_A', 'Sniper_01_Mag_A', 'weapon_mag', 'mag'),
        ('SM_Sniper_01_Scope_B', ('Sniper_01_Scope_B', '@lens'), 'Sight_Close'),
        ('SM_Sniper_01_Stock_A', 'Sniper_01_Stock_A', 'Stock'),
    ],
    'Rocket': [
        ('SK_Launcher_02', ('Launcher_02_Main_A', 'Launcher_02_Main_B')),
        ('SM_Launcher_02_Mag_A', 'Launcher_02_Main_B', 'weapon_mag', 'rocket'),
        ('SM_Launcher_02_Sight_A', 'Launcher_02_Main_B', 'Sight'),
    ],
    'Shotgun': [
        ('SK_Shotgun_03', 'Shotgun_03_Main_A'),
        ('SM_Shotgun_03_Barrel_A', 'Shotgun_03_Barrel_A', 'Barrel'),
        ('SM_Shotgun_03_Pumplever_A', 'Shotgun_03_Pumphandle_A', 'weapon_pumplever', 'lever'),
        ('SM_Shotgun_03_Stock_A', 'Shotgun_03_Stock_A', 'Stock'),
        ('SM_Shotgun_03_Shell_A', 'Shotgun_03_Shell_A', 'Mag', 'shell'),
        ('SM_Shotgun_03_Hammer_A', 'Shotgun_03_Pumphandle_A', 'weapon_hammer', 'hammer'),
    ],
    'Machine': [
        ('SK_LMG_01', ('LMG_01_Belt_A', 'LMG_01_Barrel_A', 'LMG_01_Main_A')),
        ('SM_LMG_01_Mag_A', 'LMG_01_Mag_A', 'weapon_mag', 'mag'),
        ('SM_LMG_01_Sight_A', 'LMG_01_Sight_A', 'Sight'),
        ('SM_LMG_01_Stock_A', 'LMG_01_ButtStock_A', 'Stock'),
    ],
    'Smg': [
        ('SK_MP5_01', 'MP5_01_Main_A'),
        ('SM_MP5_01_Barrel_A', 'MP5_01_Barrel_A', 'Barrel'),
        ('SM_MP5_01_Mag_A', 'MP5_01_Mag_A', 'weapon_mag', 'mag'),
        ('SM_MP5_01_Stock_B', 'MP5_01_Stock_B', 'Stock'),
        ('SM_RedDotSight_01_A', ('RedDotSight_01_A', None), (.092, 0, .146)),
    ],
    'Carbine': [
        ('SK_ScarH_01_Main', 'ScarH_01_A'),
        ('SM_ScarH_01_Barrel_A', 'ScarH_01_Barrel_A', 'Barrel'),
        ('SM_ScarH_01_Grip_A', 'ScarH_01_Grip_A', 'Grip'),
        ('SM_ScarH_01_Magazine_A', 'ScarH_01_Magazine_A', 'weapon_belt_01', 'mag'),
        ('SM_ScarH_01_Stock_A', 'ScarH_01_Stock_A', 'Stock'),
        ('SM_ScarH_01_StockFold_A', 'ScarH_01_StockFold_A', 'weapon_stock_fold'),
        ('SM_Sight_Holographic_01_A', (None, 'Holographic_01_A'), (.118, 0, .137)),
    ],
    'Healer': [('SK_HealingGun_01', ('HealingGun_01_Barrel_A', 'HealingGun_01_A', '@screen'))],
    'Frag': [('SM_GrenadeFrag_01_A', 'GrenadeFrag_01_A')],
    'Gas': [('SM_GrenadeGas_01_A', 'GrenadeGas_01_A')],
    'Fire': [('SM_GrenadeIncendiary_01_A', (None, '@fuel', 'GrenadeIncendiary_01_A'))],
    'Pad': [('SM_JumpPad_01_A', 'JumpPad_01_A')],
    'Dome': [('SM_DomeShield_01_A', 'DomeShield_01_A')],
    'Cloak': [('SM_ProximitySensor_01_A', 'ProximitySensor_01_A')],
    'Tablet': [('SK_MultiDevice_01_A', ('MultiDevice_01_A', '@panel'))],
    'Paddle': [('SM_Defibrillator_01_A', 'Defibrillator_01_A')],
    'Loot': [('SM_Harvest_CashBox_01', ('Harvest_CashBox_01', '@lights'))],
    'RocketShell': [('SM_Launcher_02_Mag_A', 'Launcher_02_Main_B'),
                    ('SM_Launcher_02_Mag_A_Fins', '@fins')],
    'Case': [('SM_EmptyShell_762', '762x51')],
    'Cartridge': [('SM_Shotgun_03_Shell_A', 'Shotgun_03_Shell_A')],
}

# Synced with Hardware in equipment.hpp. Each rigid piece has its own primitive
# even when it shares a material with another, so one draw can move it.
ROLES = ['frame', 'mag', 'bolt', 'slide', 'lever', 'hammer', 'rocket', 'shell', 'vent', 'handle']
WEIGHTS = {
    'Sniper': {'weapon_bolt': 'bolt', 'weapon_bolt_handle': 'handle'},
    'Rifle': {'weapon_carriergroup': 'bolt'},
    'Carbine': {'weapon_bolt': 'bolt'},
    'Smg': {'weapon_bolt': 'bolt', 'weapon_charginghandle': 'handle'},
    'Machine': {'weapon_handle': 'handle'},
    'Healer': {'weapon_gasvent_01': 'vent', 'weapon_gasvent_02': 'vent',
               'weapon_gasvent_03': 'vent', 'weapon_gasvent_04': 'vent'},
}
