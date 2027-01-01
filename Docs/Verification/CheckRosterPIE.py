"""Run on a clean Development Editor instance with -ExecutePythonScript and D3D12."""
import time
import traceback

import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
assert levels.load_level("/Game/Maps/L_Boot")


corrosion_cart_test = "-RealmCorrosionCartPIE" in ue.SystemLibrary.get_command_line()
corrosion_poses = {}
periodic_test = corrosion_cart_test or "-RealmPeriodicSkillsPIE" in ue.SystemLibrary.get_command_line()
burst_test = "-RealmGroundBurstsPIE" in ue.SystemLibrary.get_command_line()
direction_test = "-RealmDirectionalSkillsPIE" in ue.SystemLibrary.get_command_line()
rain_test = "-RealmSwordRainPIE" in ue.SystemLibrary.get_command_line()
cannon_test = rain_test and "-RealmSwordCannonPIE" in ue.SystemLibrary.get_command_line()
cannon_launches = []
salvo_test = rain_test or "-RealmGroundSalvosPIE" in ue.SystemLibrary.get_command_line()
siege_test = "-RealmSiegeDeployPIE" in ue.SystemLibrary.get_command_line()
sword_dash = "-RealmSwordDashPIE" in ue.SystemLibrary.get_command_line()
night_dash = "-RealmNightDashPIE" in ue.SystemLibrary.get_command_line()
dash_test = sword_dash or night_dash or "-RealmDashSkillsPIE" in ue.SystemLibrary.get_command_line()
dragon_test = "-RealmDragonBreathPIE" in ue.SystemLibrary.get_command_line()
field_test = "-RealmFieldSkillsPIE" in ue.SystemLibrary.get_command_line()
weapon_skills_test = "-RealmWeaponSkillsPIE" in ue.SystemLibrary.get_command_line()
shatter_test = "-RealmShatterArmorPIE" in ue.SystemLibrary.get_command_line()
air_control_test = "-RealmAirControlPIE" in ue.SystemLibrary.get_command_line()
mobile_test = air_control_test or "-RealmMobilePIE" in ue.SystemLibrary.get_command_line()
scout_test = "-RealmScoutPIE" in ue.SystemLibrary.get_command_line()
cloak_test = "-RealmOpticalCloakPIE" in ue.SystemLibrary.get_command_line()
ultimate_test = "-RealmUltimatePIE" in ue.SystemLibrary.get_command_line()
golem_test = "-RealmGolemPIE" in ue.SystemLibrary.get_command_line()
pyromancer_test = "-RealmPyromancerPIE" in ue.SystemLibrary.get_command_line()
rune_test = golem_test or pyromancer_test or "-RealmRunePIE" in ue.SystemLibrary.get_command_line()
knight_test = "-RealmBlackKnightPIE" in ue.SystemLibrary.get_command_line()
night_test = knight_test or "-RealmNightMilitaryPIE" in ue.SystemLibrary.get_command_line()
canopy_test = "-RealmCanopyPIE" in ue.SystemLibrary.get_command_line()
health_test = canopy_test or "-RealmHealthPIE" in ue.SystemLibrary.get_command_line()
tempo_test = "-RealmTempoPIE" in ue.SystemLibrary.get_command_line()
weapons_test = tempo_test or "-RealmWeaponsPIE" in ue.SystemLibrary.get_command_line()
barrier_test = "-RealmBarrierPIE" in ue.SystemLibrary.get_command_line()
wind_test = "-RealmWindPIE" in ue.SystemLibrary.get_command_line()
root_test = "-RealmRootPIE" in ue.SystemLibrary.get_command_line()
camp_test = "-RealmCampCardsPIE" in ue.SystemLibrary.get_command_line()
cargo_test = camp_test or "-RealmCargoPIE" in ue.SystemLibrary.get_command_line()
beast_test = "-RealmEmeraldMilitaryPIE" in ue.SystemLibrary.get_command_line()
volley_test = "-RealmTargetedVolleysPIE" in ue.SystemLibrary.get_command_line()
nightfall_test = "-RealmNightfallPIE" in ue.SystemLibrary.get_command_line()
sidebar_test = "-RealmSidebarPIE" in ue.SystemLibrary.get_command_line()
command_icons_test = "-RealmCommandIconsPIE" in ue.SystemLibrary.get_command_line()
bay_station_test = "-RealmBayStationPIE" in ue.SystemLibrary.get_command_line()
bay_forest_test = "-RealmBayForestPIE" in ue.SystemLibrary.get_command_line()
bay_train_test = "-RealmBayTrainPIE" in ue.SystemLibrary.get_command_line()
factory_art = "-RealmFactoryArtPIE" in ue.SystemLibrary.get_command_line()
grid_test = sidebar_test or factory_art or "-RealmGridResearchPIE" in ue.SystemLibrary.get_command_line()
facility_test = grid_test or "-RealmFacilityOrdersPIE" in ue.SystemLibrary.get_command_line()
harvest_test = "-RealmHarvestCardsPIE" in ue.SystemLibrary.get_command_line()
guest_civ = "EMR" if burst_test or field_test or weapon_skills_test or wind_test or root_test or cargo_test or beast_test else "FED" if facility_test or volley_test or siege_test or salvo_test or weapons_test else "NGT" if nightfall_test or dragon_test or periodic_test or health_test or night_test or harvest_test or shatter_test else "ARC"
if mobile_test or sword_dash or rain_test:
    guest_civ = "TAI"
elif night_dash:
    guest_civ = "NGT"
restoration_test = "-RealmRestorationPIE" in ue.SystemLibrary.get_command_line()
station_test = "-RealmStationPIE" in ue.SystemLibrary.get_command_line()
refinery_test = "-RealmRefineryPIE" in ue.SystemLibrary.get_command_line()
shed_test = "-RealmCrystalShedPIE" in ue.SystemLibrary.get_command_line()
kiln_test = "-RealmCrystalKilnPIE" in ue.SystemLibrary.get_command_line()
yard_test = "-RealmDiscipleYardPIE" in ue.SystemLibrary.get_command_line()
circle_test = "-RealmSpiritCirclePIE" in ue.SystemLibrary.get_command_line()
branch_test = "-RealmBranchSanctumPIE" in ue.SystemLibrary.get_command_line()
vine_test = "-RealmVineTowerPIE" in ue.SystemLibrary.get_command_line()
ward_test = "-RealmSwordWardPIE" in ue.SystemLibrary.get_command_line()
thunder_test = "-RealmThunderArrayPIE" in ue.SystemLibrary.get_command_line()
wind_test = "-RealmWindTreePIE" in ue.SystemLibrary.get_command_line()
migration_test = "-RealmMigrationCampPIE" in ue.SystemLibrary.get_command_line()
nest_test = "-RealmEagleNestPIE" in ue.SystemLibrary.get_command_line()
pen_test = "-RealmBeastPenPIE" in ue.SystemLibrary.get_command_line()
grove_test = "-RealmAncientGrovePIE" in ue.SystemLibrary.get_command_line()
bloom_test = "-RealmWorldBloomPIE" in ue.SystemLibrary.get_command_line()
elder_test = "-RealmElderCouncilPIE" in ue.SystemLibrary.get_command_line()
hall_test = "-RealmScriptureHallPIE" in ue.SystemLibrary.get_command_line()
forge_test = "-RealmSpiritForgePIE" in ue.SystemLibrary.get_command_line()
peak_test = "-RealmSwordPeakPIE" in ue.SystemLibrary.get_command_line()
altar_test = "-RealmTribulationAltarPIE" in ue.SystemLibrary.get_command_line()
shrine_test = "-RealmHeavenShrinePIE" in ue.SystemLibrary.get_command_line()
barracks_test = "-RealmBarracksPIE" in ue.SystemLibrary.get_command_line()
fusion_test = "-RealmFusionPIE" in ue.SystemLibrary.get_command_line()
sentry_test = "-RealmSentryPIE" in ue.SystemLibrary.get_command_line()
lab_test = "-RealmResearchLabPIE" in ue.SystemLibrary.get_command_line()
airbase_test = "-RealmAirbasePIE" in ue.SystemLibrary.get_command_line()
skyshield_test = "-RealmSkyShieldPIE" in ue.SystemLibrary.get_command_line()
outpost_test = "-RealmOutpostPIE" in ue.SystemLibrary.get_command_line()
quantum_test = "-RealmQuantumPIE" in ue.SystemLibrary.get_command_line()
relay_test = "-RealmRelayPIE" in ue.SystemLibrary.get_command_line()
scholar_test = "-RealmScholarPIE" in ue.SystemLibrary.get_command_line()
specialist_test = "-RealmSpecialistPIE" in ue.SystemLibrary.get_command_line()
aerie_test = "-RealmAeriePIE" in ue.SystemLibrary.get_command_line()
archmage_test = "-RealmArchmagePIE" in ue.SystemLibrary.get_command_line()
campus_test = "-RealmCampusPIE" in ue.SystemLibrary.get_command_line()
towers_test = "-RealmTowersPIE" in ue.SystemLibrary.get_command_line()
industry_test = "-RealmIndustryPIE" in ue.SystemLibrary.get_command_line()
arc_sky_test = "-RealmArcSkyPIE" in ue.SystemLibrary.get_command_line()
arc_gate_test = "-RealmArcGatePIE" in ue.SystemLibrary.get_command_line()
observatory_test = "-RealmObservatoryPIE" in ue.SystemLibrary.get_command_line()
colossus_test = "-RealmColossusPIE" in ue.SystemLibrary.get_command_line()
tier_two_site = airbase_test or skyshield_test or outpost_test
sanctum_test = "-RealmSanctumPIE" in ue.SystemLibrary.get_command_line()
mountain_test = "-RealmMountainGatePIE" in ue.SystemLibrary.get_command_line()
court_test = "-RealmNightCourtPIE" in ue.SystemLibrary.get_command_line()
collector_test = "-RealmCollectorPIE" in ue.SystemLibrary.get_command_line()
puppet_test = "-RealmPuppetPIE" in ue.SystemLibrary.get_command_line()
pack_test = "-RealmPackTrainPIE" in ue.SystemLibrary.get_command_line()
cart_test = "-RealmSoulCartPIE" in ue.SystemLibrary.get_command_line()
furnace_test = "-RealmNightFurnacePIE" in ue.SystemLibrary.get_command_line()
graveyard_test = "-RealmNightGraveyardPIE" in ue.SystemLibrary.get_command_line()
name_tower_test = "-RealmNameTowerPIE" in ue.SystemLibrary.get_command_line()
bone_watch_test = "-RealmBoneWatchPIE" in ue.SystemLibrary.get_command_line()
soul_spire_test = "-RealmSoulSpirePIE" in ue.SystemLibrary.get_command_line()
nether_stele_test = "-RealmNetherStelePIE" in ue.SystemLibrary.get_command_line()
memory_gallery_test = "-RealmMemoryGalleryPIE" in ue.SystemLibrary.get_command_line()
black_iron_foundry_test = "-RealmBlackIronFoundryPIE" in ue.SystemLibrary.get_command_line()
night_wing_nest_test = "-RealmNightWingNestPIE" in ue.SystemLibrary.get_command_line()
ancient_tomb_test = "-RealmAncientTombPIE" in ue.SystemLibrary.get_command_line()
soul_palace_test = "-RealmSoulPalacePIE" in ue.SystemLibrary.get_command_line()
if (cart_test or furnace_test or graveyard_test or name_tower_test or bone_watch_test or memory_gallery_test
        or black_iron_foundry_test or night_wing_nest_test or soul_spire_test or nether_stele_test or ancient_tomb_test or soul_palace_test):
    guest_civ = "NGT"
disciple_test = "-RealmDisciplePIE" in ue.SystemLibrary.get_command_line()
elf_test = "-RealmElfScoutPIE" in ue.SystemLibrary.get_command_line()
wraith_test = "-RealmWraithScoutPIE" in ue.SystemLibrary.get_command_line()
night_infantry = "-RealmNightInfantryPIE" in ue.SystemLibrary.get_command_line()
nightmare_test = "-RealmNightmarePIE" in ue.SystemLibrary.get_command_line()
name_priest_test = "-RealmNamePriestPIE" in ue.SystemLibrary.get_command_line()
night_wings_test = "-RealmNightWingsPIE" in ue.SystemLibrary.get_command_line()
night_veil_test = "-RealmNightVeilPIE" in ue.SystemLibrary.get_command_line()
night_bone_test = "-RealmNightBonePIE" in ue.SystemLibrary.get_command_line()
if wraith_test or court_test or night_infantry or nightmare_test or name_priest_test or night_wings_test or night_veil_test or night_bone_test:
    guest_civ = "NGT"
taixu_infantry = "-RealmTaixuInfantryPIE" in ue.SystemLibrary.get_command_line()
taixu_riders = "-RealmTaixuRiderPIE" in ue.SystemLibrary.get_command_line()
herbalist = "-RealmHerbalistPIE" in ue.SystemLibrary.get_command_line()
sky_junk = "-RealmSkyJunkPIE" in ue.SystemLibrary.get_command_line()
shade = "-RealmShadePIE" in ue.SystemLibrary.get_command_line()
master_test = "-RealmFormationMasterPIE" in ue.SystemLibrary.get_command_line()
lord_test = "-RealmSwordLordPIE" in ue.SystemLibrary.get_command_line()
dragon_test = "-RealmSkyDragonPIE" in ue.SystemLibrary.get_command_line()
if (puppet_test or disciple_test or mountain_test or taixu_infantry or taixu_riders or herbalist
        or sky_junk or shade or master_test or lord_test or dragon_test or kiln_test or yard_test or circle_test or branch_test or ward_test or thunder_test or hall_test or forge_test or peak_test or altar_test or shrine_test):
    guest_civ = "TAI"
if station_test or refinery_test or barracks_test or fusion_test or sentry_test or lab_test or tier_two_site or quantum_test or relay_test:
    guest_civ = "FED"
emerald_infantry = "-RealmEmeraldInfantryPIE" in ue.SystemLibrary.get_command_line()
emerald_mounts = "-RealmEmeraldMountPIE" in ue.SystemLibrary.get_command_line()
emerald_elites = "-RealmEmeraldElitePIE" in ue.SystemLibrary.get_command_line()
if migration_test or wind_test or nest_test or pen_test or grove_test or bloom_test or elder_test or vine_test or shed_test or restoration_test or pack_test or elf_test or emerald_infantry or emerald_mounts or emerald_elites:
    guest_civ = "EMR"
phase = 0
last = 0
home = original = plane_name = soldier_name = dash_goal = None
start_age = 0
last_sites = 0
returning_to_base = False


def check():
    global phase, last, home, original, start_age, plane_name, soldier_name, dash_goal
    global last_sites, returning_to_base
    fast = ((bay_train_test and phase >= 5) or (factory_art and phase >= 17) or ((station_test or refinery_test or sanctum_test or mountain_test or court_test) and phase >= 7)
            or ((migration_test or wind_test or nest_test or pen_test or grove_test or bloom_test or elder_test or vine_test or bone_watch_test or soul_spire_test or nether_stele_test or memory_gallery_test or black_iron_foundry_test or night_wing_nest_test or ancient_tomb_test or soul_palace_test or shed_test or furnace_test or kiln_test or circle_test or branch_test or ward_test or thunder_test or hall_test or forge_test or peak_test or altar_test or shrine_test) and phase >= 6)
            or ((barracks_test or yard_test) and phase >= 8)
            or ((graveyard_test or name_tower_test) and phase >= 7)
            or (sentry_test and phase >= 8)
            or (lab_test and phase >= 10)
            or (airbase_test and phase >= 13)
            or (skyshield_test and phase >= 13)
            or (quantum_test and phase >= 9)
            or (scholar_test and phase >= 7)
            or (specialist_test and phase >= 7)
            or ((aerie_test or taixu_infantry or taixu_riders or herbalist or sky_junk or shade or master_test or lord_test or dragon_test) and phase >= 6)
            or ((night_bone_test or night_veil_test or night_wings_test or name_priest_test or nightmare_test or night_infantry or emerald_infantry or emerald_mounts or emerald_elites or archmage_test) and phase >= 6)
            or ((campus_test or towers_test or industry_test or arc_sky_test or arc_gate_test or observatory_test) and phase >= 6)
            or (colossus_test and phase >= 6)
            or ((pack_test or cart_test) and phase >= 6)
            or (corrosion_cart_test and phase >= 14)
            or (pyromancer_test and phase >= 15) or (cannon_test and phase >= 15))
    if frames - last < (2 if fast else 20):
        return False
    if phase < 5:
        pcs = [p for p in ue.ObjectIterator(ue.RealmLobbyController)
               if p.get_world() and p.is_local_controller() and p.get_world().get_name().endswith('L_Boot')]
        if len(pcs) != 2:
            return False
        host, guest = sorted(pcs, key=lambda pc: not pc.has_authority())
        if phase == 0:
            host.choose(0, 'NGT' if guest_civ == 'FED' else 'FED')
            ai = ['NGT' if guest_civ == 'EMR' else 'EMR', 'NGT' if guest_civ == 'ARC' else 'ARC', 'NGT' if guest_civ == 'TAI' else 'TAI']
            for i, civ in enumerate(ai, 2):
                host.configure_ai(i, True)
                host.choose(i, civ)
        elif phase == 1:
            assert str(guest.choice(4)) == ('NGT' if guest_civ == 'TAI' else 'TAI')
            guest.choose(1, guest_civ)
        elif phase == 2:
            assert str(host.choice(1)) == guest_civ
            host.launch()
            assert '准备' in host.notice()
            guest.ready(True)
        elif phase == 3:
            assert host.is_seat_ready(1)
            host.ready(True)
        elif phase == 4:
            assert guest.is_seat_ready(0)
            ue.log("GARDEN PIE launching five seats")
            host.launch()
        phase += 1
        last = frames
        return False
    pcs = [p for p in ue.ObjectIterator(ue.RealmPlayerController)
           if p.get_world() and p.is_local_controller() and p.get_world().get_name().endswith('L_BAY')]
    if len(pcs) != 2:
        return False
    host, guest = sorted(pcs, key=lambda pc: not pc.has_authority())
    if guest.battle_seat() != 1 or guest.countdown() or guest.observed_balance() <= 0:
        return False
    assert host.observed_elements() == 0
    if bay_train_test:
        # Two stationary scouts 49 m apart. At 43.75 cm per step the whole train passes each
        # scout in turn. Sample inside the overlap windows, then on the empty track between them.
        def train(pc, action):
            cmd = f"Realm.TestBayStation {action} 3100 8000"
            ue.SystemLibrary.execute_console_command(pc.get_world(), cmd, pc)
            return ue.SystemLibrary.get_console_variable_int_value("Realm.BayStationResult")

        if phase == 5:
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 0.5)
            assert train(host, "Place") == 1
        else:
            stages = (
                ("departure", 1, 25, (1100, 2200)),
                ("host only", 45, 98, (1107, 2200)),
                ("between scouts", 118, 135, (1100, 2200)),
                ("guest only", 156, 208, (1100, 2207)),
                ("past both", 226, 239, (1100, 2200)),
                ("cleared", 240, 270, (1107, 2207)),
            )
            label, first, final, expected = stages[phase - 6]
            readings = tuple(train(pc, "Read") for pc in (host, guest))
            assert min(readings) >= 0, (label, readings)
            if not min(readings):
                if frames - last < 240:
                    return False
                raise AssertionError((label, "waiting for scout replication", readings))
            steps = tuple(value // 10000 for value in readings)
            values = tuple(value % 10000 for value in readings)
            assert max(steps) <= final, (label, steps, values)
            if min(steps) < first:
                return False
            assert values == expected, (label, steps, values, expected)
            ue.log(f"GARDEN train {label} host/guest steps={steps} masks={values}")
            if phase == 5 + len(stages):
                ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
                ue.log("GARDEN PIE passed, BAY train follows both seat clocks and local sight through departure")
                return True
        last = frames
        phase += 1
        return False
    if bay_station_test or bay_forest_test:
        # Scout sight is 24 m. Observers stay outside the 13 m cutaway and
        # outside attack range. Each pair gives (visible scout mask, hidden mesh mask).
        stages = (
            ("empty", -5500, 5500, (1, 0), (2, 0)),
            ("host enters unseen", -300, 5500, (1, 3), (2, 0)),
            ("guest sees host", -300, 1700, (3, 3), (3, 3)),
            ("guest loses host", -300, 5500, (1, 3), (2, 0)),
            ("host exits", 1550, 5500, (1, 0), (2, 0)),
            ("guest enters unseen", -5500, 300, (1, 0), (2, 3)),
            ("host sees guest", -1700, 300, (3, 3), (3, 3)),
            ("host loses guest", -5500, 300, (1, 0), (2, 3)),
            ("guest exits", -5500, -1550, (1, 0), (2, 0)),
        )
        if bay_forest_test:
            # Bit 0 is the west tree, bit 1 its opposite. Each has a 720 cm crown.
            stages = (
                ("empty", -6700, 6700, (1, 0), (2, 0)),
                ("host enters unseen", -4700, 6700, (1, 1), (2, 0)),
                ("guest sees host", -4700, -6700, (3, 1), (3, 1)),
                ("guest loses host", -4700, 6700, (1, 1), (2, 0)),
                ("both enter unseen", -4700, 4700, (1, 1), (2, 2)),
                ("guest enters unseen", -6700, 4700, (1, 0), (2, 2)),
                ("host sees guest", 6700, 4700, (3, 2), (3, 2)),
                ("host loses guest", -6700, 4700, (1, 0), (2, 2)),
                ("guest exits", -6700, 6700, (1, 0), (2, 0)),
            )
        index, reading = divmod(phase - 5, 2)
        label, host_y, guest_y, host_expected, guest_expected = stages[index]

        def station(pc, action):
            cmd = f"Realm.TestBayStation {action} {host_y} {guest_y}"
            ue.SystemLibrary.execute_console_command(pc.get_world(), cmd, pc)
            return ue.SystemLibrary.get_console_variable_int_value("Realm.BayStationResult")

        if not reading:
            assert station(host, "Place") == 1, label
        else:
            values = (station(host, "Read"), station(guest, "Read"))
            expected = tuple(1000 * seat + 100 * seen + cut
                             for seat, (seen, cut) in enumerate((host_expected, guest_expected), 1))
            if values != expected and min(values) >= 0 and frames - last < 120:
                return False
            assert values == expected, (label, values, expected)
            scene = "forest" if bay_forest_test else "station"
            ue.log(f"GARDEN {scene} {label} host/guest {values}")
            if index == len(stages) - 1:
                ue.log(f"GARDEN PIE passed, BAY {scene} follows local sight, both scouts enter, reveal, hide and exit")
                return True
        last = frames
        phase += 1
        return False
    if command_icons_test:
        # Give Slate the usual 20 frames between changing a selection and
        # reading its geometry. Keep the other seat untouched during changes.
        stages = (("Core", "Core"), ("Scout", "Core"), ("Scout", "Scout"),
                  ("Worker", "Scout"), ("Worker", "Worker"), ("Scout", "Scout"),
                  ("Empty", "Scout"), ("Empty", "Empty"))
        index = phase - 5

        def inspect(pc, action):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.TestCommandIcons " + action, pc)
            result = ue.SystemLibrary.get_console_variable_int_value("Realm.CommandIconResult")
            assert result == pc.battle_seat() + 1, (phase, action, pc.battle_seat(), result)

        if index:
            for pc, stage in zip((host, guest), stages[index-1]):
                inspect(pc, "Check" + stage)
        if index == len(stages):
            ue.log("GARDEN PIE passed, FED and ARC command icons isolated across core, scout, worker and clear")
            return True
        for seat, pc in enumerate((host, guest)):
            if not index or stages[index][seat] != stages[index-1][seat]:
                inspect(pc, stages[index][seat])
        phase += 1
        last = frames
        return False
    buildings = ue.GameplayStatics.get_all_actors_of_class(guest.get_world(), ue.RealmBuilding)
    units = ue.GameplayStatics.get_all_actors_of_class(guest.get_world(), ue.RealmUnit)
    # Allow Slate to repaint prerequisites after the client receives a completed site.
    if len(buildings) != last_sites and phase in (6, 7, 8):
        last_sites = len(buildings)
        last = frames
        return False

    def screen(point):
        return ue.GameplayStatics.project_world_to_screen(guest, point, False)

    def click(tag):
        command = "Realm.TestSidebarChoice " if sidebar_test and tag != "FED_A18" else "Realm.TestRosterChoice "
        ue.SystemLibrary.execute_console_command(guest.get_world(), command + tag, guest)

    def select(point):
        pixel = screen(point)
        guest.select_screen(pixel, pixel, False, False)
        assert guest.get_selection_count() == 1

    def school_site(kind):
        if rune_test or periodic_test or campus_test or graveyard_test or name_tower_test:
            # Snap once so half-cell starting positions cannot shift the academy onto the flank road.
            x, y = {"B04": (1000, 1200), "B03": (-1400, 1200), "B06": (1400, 2400),
                    "B07": (-1400, 2400), "B11": (2000, 1200)}[kind]
            return ue.Vector((home.x + 100) // 200 * 200 + x, (home.y + 100) // 200 * 200 + y, 0)
        # At the east spawn the southern sites overlap the protected quay.
        if direction_test or siege_test:
            offsets = {"B04": (1400, 1200), "B03": (-1400, 1200), "B06": (1400, 2400), "B08": (-1400, 2400)}
        else:
            offsets = {"B04": (1400, -1400), "B03": (-1400, -1400), "B06": (-1800, 1000), "B08": (0, -2600)}
        x, y = offsets[kind]
        return home + ue.Vector(x, y, 0)

    def ability_bar(player):
        bars = [bar for bar in ue.ObjectIterator(ue.RealmAbilityBar)
                if bar.get_world() == player.get_world() and bar.is_in_viewport()]
        assert len(bars) == 1, len(bars)
        return bars[0].ability_summary()

    if altar_test:
        center = ue.Vector(-100, -11400, 0)
        pcs = [guest, host]

        def altar_command(action):
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TribulationAltarProbe " + action, host)

        def altar_pose(pc):
            sites = [b for b in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmBuilding)
                     if b.actor_has_tag("TAI_B11_Mesh") and not b.get_editor_property("hidden")
                     and (b.get_actor_location() - center).length() < 5]
            if not sites:
                return None
            meshes = sites[0].get_components_by_class(ue.StaticMeshComponent)

            def part(name):
                mesh, = [m for m in meshes if m.component_has_tag("Altar" + name)]
                return mesh

            return (part("Lift").get_editor_property("relative_location").z,
                    part("GateL").get_editor_property("relative_rotation").yaw,
                    part("GateR").get_editor_property("relative_rotation").yaw,
                    part("Ring").get_editor_property("relative_scale3d").z,
                    (part("Base").get_socket_location("AirExit") - center - ue.Vector(0, 750, 1200)).length(),
                    (part("Base").get_socket_location("Exit") - center - ue.Vector(0, 750, 0)).length())

        def delivered(pc, air=True):
            point = center + ue.Vector(0, 750, 1200 if air else 0)
            return sum(1 for unit in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)
                       if unit.actor_has_tag("TAI_U15_Mesh" if air else "TAI_U13_Mesh") and not unit.get_editor_property("hidden")
                       and (unit.get_actor_location() - point).length() < 10)

        if phase == 5:
            altar_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
        else:
            poses = [altar_pose(pc) for pc in pcs]
            remains = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "AltarRemnant")) for pc in pcs]
            assert time.monotonic() - start_age < 55, (phase, poses, remains)
            if phase < 14 and not all(poses):
                assert phase == 6, (phase, poses)
                return False
            if poses[1]:
                z, left, right, ring, air_offset, ground_offset = poses[1]
                assert abs(z-248) < .1 and abs(left)+abs(right) < .1 and max(air_offset, ground_offset) < .2, poses
            if poses[0]:
                z, left, right, ring, air_offset, ground_offset = poses[0]
                assert max(air_offset, ground_offset) < .2 and abs(left+right) < .2, poses
            if phase == 6:
                if ring < .99:
                    return False
                altar_command("Queue")
            elif phase == 7:
                if z < 355:
                    return False
                ue.log(f"GARDEN altar lift guest and host {poses}")
                altar_command("Pause")
                start_age = time.monotonic()
                original = None
            elif phase == 8:
                if time.monotonic() - start_age < .4:
                    return False
                if original is None:
                    original = z
                if time.monotonic() - start_age < 1.2:
                    return False
                assert abs(z-original) < .1 and z < 635, poses
                ue.log(f"GARDEN altar paused {poses}")
                altar_command("Resume")
            elif phase == 9:
                if z < 635 or abs(left) > .1:
                    return False
                ue.log(f"GARDEN altar resumed {poses}")
                start_age = time.monotonic()
            elif phase == 10:
                if time.monotonic() - start_age < 1.2:
                    return False
                assert z > 635 and abs(left) < .1 and not delivered(guest), poses
                ue.log(f"GARDEN altar blocked {poses}")
                altar_command("Clear")
            elif phase == 11:
                if z > 248.1 or delivered(guest) != 1:
                    return False
                ue.log(f"GARDEN altar dragon at exit {delivered(guest)}")
                altar_command("Ground")
            elif phase == 12:
                if left < 42:
                    return False
                assert abs(z-248) < .1, poses
                ue.log(f"GARDEN altar guest doors {poses}")
            elif phase == 13:
                if left > .1 or delivered(guest, False) != 1:
                    return False
                ue.log(f"GARDEN altar master at exit {delivered(guest, False)}")
                altar_command("Destroy")
            elif phase == 14:
                if remains != [1, 1]:
                    return False
                ue.log(f"GARDEN altar remains {remains}")
            elif phase == 15:
                if any(remains) or any(poses):
                    return False
                ue.log("GARDEN PIE passed, guest altar production private and destruction witnessed")
                return True
    elif nest_test:
        center = ue.Vector(-100, -11400, 0)
        pcs = [guest, host]

        def nest_command(action):
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.EagleNestProbe " + action, host)

        def nest_pose(pc):
            sites = [b for b in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmBuilding)
                     if b.actor_has_tag("EMR_B08_Mesh") and not b.get_editor_property("hidden")
                     and (b.get_actor_location() - center).length() < 5]
            if not sites:
                return None
            meshes = sites[0].get_components_by_class(ue.StaticMeshComponent)

            def part(name):
                mesh, = [m for m in meshes if m.component_has_tag("Nest" + name)]
                return mesh

            return (part("Bowl").get_editor_property("relative_location").z,
                    part("PerchL").get_editor_property("relative_rotation").yaw,
                    part("PerchR").get_editor_property("relative_rotation").yaw,
                    part("ForkR").get_editor_property("relative_scale3d").z,
                    (part("Base").get_socket_location("AirExit") - center - ue.Vector(0, 750, 1200)).length())

        def delivered(pc):
            point = center + ue.Vector(0, 750, 1200)
            return sum(1 for unit in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)
                       if unit.actor_has_tag("EMR_U10_Mesh") and not unit.get_editor_property("hidden")
                       and (unit.get_actor_location() - point).length() < 10)

        if phase == 5:
            nest_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
        else:
            poses = [nest_pose(pc) for pc in pcs]
            remains = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "NestRemnant")) for pc in pcs]
            assert time.monotonic() - start_age < 55, (phase, poses, remains)
            if phase < 12 and not all(poses):
                assert phase == 6, (phase, poses)
                return False
            if poses[1]:
                z, left, right, span, offset = poses[1]
                assert abs(z-545) < .1 and abs(left) < .1 and abs(right) < .1 and offset < .2, poses
            if poses[0]:
                z, left, right, span, offset = poses[0]
                assert offset < .2 and abs(left+right) < .1, poses
            if phase == 6:
                if span < .99:
                    return False
                nest_command("Queue")
            elif phase == 7:
                if left < 14:
                    return False
                ue.log(f"GARDEN nest opening guest and host {poses}")
                nest_command("Pause")
                start_age = time.monotonic()
                original = None
            elif phase == 8:
                if time.monotonic() - start_age < .4:
                    return False
                if original is None:
                    original = left
                if time.monotonic() - start_age < 1.2:
                    return False
                assert abs(left-original) < .1 and 14 <= left < 100, poses
                ue.log(f"GARDEN nest paused {poses}")
                nest_command("Resume")
            elif phase == 9:
                if left < 103 or right > -103:
                    return False
                ue.log(f"GARDEN nest resumed {poses}")
                start_age = time.monotonic()
            elif phase == 10:
                if time.monotonic() - start_age < 1.2:
                    return False
                assert left > 103 and right < -103 and not delivered(guest), poses
                ue.log(f"GARDEN nest blocked {poses}")
                nest_command("Clear")
            elif phase == 11:
                if abs(left) > .1 or delivered(guest) != 1:
                    return False
                ue.log(f"GARDEN nest rider at exit {delivered(guest)}")
                nest_command("Destroy")
            elif phase == 12:
                if remains != [1, 1]:
                    return False
                ue.log(f"GARDEN nest remains {remains}")
            elif phase == 13:
                if any(remains) or any(poses):
                    return False
                ue.log("GARDEN PIE passed, guest nest production private and destruction witnessed")
                return True
    elif peak_test:
        center = ue.Vector(-100, -11400, 0)
        pcs = [guest, host]

        def peak_command(action):
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.SwordPeakProbe " + action, host)

        def peak_pose(pc):
            sites = [b for b in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmBuilding)
                     if b.actor_has_tag("TAI_B08_Mesh") and not b.get_editor_property("hidden")
                     and (b.get_actor_location() - center).length() < 5]
            if not sites:
                return None
            meshes = sites[0].get_components_by_class(ue.StaticMeshComponent)

            def part(name):
                mesh, = [m for m in meshes if m.component_has_tag("Peak" + name)]
                return mesh

            return (part("Deck").get_editor_property("relative_location").z,
                    part("CloudL").get_editor_property("relative_rotation").yaw,
                    part("CloudR").get_editor_property("relative_rotation").yaw,
                    part("Span2").get_editor_property("relative_scale3d").y,
                    (part("Base").get_socket_location("AirExit") - center - ue.Vector(0, 750, 1200)).length())

        def delivered(pc):
            point = center + ue.Vector(0, 750, 1200)
            return sum(1 for unit in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)
                       if unit.actor_has_tag("TAI_U10_Mesh") and not unit.get_editor_property("hidden")
                       and (unit.get_actor_location() - point).length() < 10)

        if phase == 5:
            peak_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
        else:
            poses = [peak_pose(pc) for pc in pcs]
            remains = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "PeakRemnant")) for pc in pcs]
            assert time.monotonic() - start_age < 55, (phase, poses, remains)
            if phase < 12 and not all(poses):
                assert phase == 6, (phase, poses)
                return False
            if poses[1]:
                z, left, right, span, offset = poses[1]
                assert abs(z-694) < .1 and abs(left-right) < .1 and offset < .2, poses
            if poses[0]:
                z, left, right, span, offset = poses[0]
                assert offset < .2, poses
            if phase == 6:
                if span < .99:
                    return False
                peak_command("Queue")
            elif phase == 7:
                if z < 748:
                    return False
                ue.log(f"GARDEN peak lift guest and host {poses}")
                peak_command("Pause")
                start_age = time.monotonic()
                original = None
            elif phase == 8:
                if time.monotonic() - start_age < .4:
                    return False
                if original is None:
                    original = z
                if time.monotonic() - start_age < 1.2:
                    return False
                assert abs(z-original) < .1 and z < 848, poses
                ue.log(f"GARDEN peak paused {poses}")
                peak_command("Resume")
            elif phase == 9:
                if z < 849 or left-right < 68:
                    return False
                ue.log(f"GARDEN peak resumed {poses}")
                start_age = time.monotonic()
            elif phase == 10:
                if time.monotonic() - start_age < 1.2:
                    return False
                assert z > 849 and left-right > 68 and not delivered(guest), poses
                ue.log(f"GARDEN peak blocked {poses}")
                peak_command("Clear")
            elif phase == 11:
                if z > 694.1 or delivered(guest) != 1:
                    return False
                ue.log(f"GARDEN peak guard at exit {delivered(guest)}")
                peak_command("Destroy")
            elif phase == 12:
                if remains != [1, 1]:
                    return False
                ue.log(f"GARDEN peak remains {remains}")
            elif phase == 13:
                if any(remains) or any(poses):
                    return False
                ue.log("GARDEN PIE passed, guest peak production private and destruction witnessed")
                return True
    elif grove_test:
        center = ue.Vector(-100, -11400, 0)
        exit_point = center + ue.Vector(0, 750, 0)
        pcs = [guest, host]
        now = ue.GameplayStatics.get_time_seconds(host.get_world())

        def grove_command(action, pc=host):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.AncientGroveProbe " + action, pc)

        def grove_pose(pc):
            sites = [b for b in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmBuilding)
                     if b.actor_has_tag("EMR_B11_Mesh") and not b.get_editor_property("hidden")
                     and (b.get_actor_location() - center).length() < 5]
            if not sites:
                return None
            site, = sites
            meshes = site.get_components_by_class(ue.StaticMeshComponent)

            def part(name):
                mesh, = [m for m in meshes if m.component_has_tag("Grove" + name)]
                return mesh

            base = part("Base")
            assert (base.get_socket_location("Exit") - exit_point).length() < .2
            left = part("CrownL").get_editor_property("relative_location").x
            right = part("CrownR").get_editor_property("relative_location").x
            bridge = part("Bridge").get_editor_property("relative_rotation").roll
            cracks = (part("CrackL").is_visible(), part("CrackR").is_visible())
            ready = all(part(tag).is_visible() for tag in ("Base", "TrunkL", "TrunkR", "CrownL", "CrownR", "Bridge", "Motes"))
            grove_command("Read", pc)
            remaining = ue.SystemLibrary.get_console_variable_int_value("Realm.GroveRemaining")
            paused = ue.SystemLibrary.get_console_variable_int_value("Realm.GrovePaused")
            return (left, right, bridge), cracks, ready, remaining, paused

        def grove_units(pc):
            hunters = []
            blocked = False
            for unit in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit):
                if unit.get_editor_property("hidden"):
                    continue
                if unit.actor_has_tag("EMR_U12_Mesh"):
                    # Check every hunter, including an extra recruit spawned away from the socket.
                    assert (unit.get_actor_location() - exit_point).length() < 10, unit.get_actor_location()
                    hunters.append(unit.get_name())
                elif unit.actor_has_tag("EMR_U02_Mesh") and (unit.get_actor_location() - exit_point).length() < 10:
                    blocked = True
            return hunters, blocked

        def smooth(value):
            t = min(1., max(0., value / 32.))
            return t * t * (3 - 2 * t)

        if phase == 5:
            grove_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = now
        else:
            poses = [grove_pose(pc) for pc in pcs]
            units_at_grove = [grove_units(pc) for pc in pcs]
            hunters = [group for group, _ in units_at_grove]
            blocked = [present for _, present in units_at_grove]
            wrecks = [ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "GroveRemnant") for pc in pcs]
            assert now - start_age < 35, (phase, poses, hunters, wrecks)
            assert all(len(group) <= 1 for group in hunters + wrecks), (phase, hunters, wrecks)
            if phase < 16:
                assert not any(wrecks)
                if phase == 6 and (now - start_age < 2.5 or not all(poses) or not all(p[2] for p in poses)):
                    return False
                assert all(poses) and all(p[2] for p in poses), (phase, poses)
                (left, right, bridge), _, _, remaining, paused = poses[0]
                if phase == 6:
                    if any(p[3] == -2 for p in poses):
                        return False
                    home = poses[1][0][:2]
                # Compare both crowns to their assembled pivots, including after delivery.
                opening = home[0] - left
                assert abs(opening - (right - home[1])) < .2 and -.2 <= opening <= 108.2, poses
                assert -64.2 <= bridge <= .2 and (bridge < -63.8 or opening > 107.8 or phase == 13), poses
                assert poses[1][3:] == (-1, 0) and poses[1][0][:2] == home and abs(poses[1][0][2] + 64) < .2, poses
                assert remaining >= -1, poses
                if phase < 15:
                    assert not any(any(p[1]) for p in poses), poses
                if phase < 13:
                    assert not any(hunters) and all(blocked), (phase, units_at_grove)
            if phase >= 14:
                assert hunters == original, (phase, hunters, original)
            if phase == 6:
                assert remaining == -1 and abs(opening) < .2 and abs(bridge + 64) < .2, poses
                ue.log(f"GARDEN grove idle guest and host {poses}")
                grove_command("Queue")
            elif phase in (7, 9):
                # Stop once in each motion, letting the guest receive the server's final paid step.
                if remaining < 0 or paused or remaining > (68 if phase == 7 else 30):
                    return False
                assert (0 < opening < 108 if phase == 7 else -64 < bridge < 0), poses
                grove_command("Pause")
                original = None
            elif phase in (8, 10):
                if not paused:
                    assert original is None, poses
                    return False
                if original is None:
                    original = remaining, now
                assert remaining == original[0] and (48 < remaining < 80 if phase == 8 else 8 < remaining < 40), poses
                assert abs(opening - 108 * smooth(80 - remaining)) < .2, poses
                assert abs(bridge + 64 - 64 * smooth(40 - remaining)) < .2, poses
                if now - original[1] < .7:
                    return False
                ue.log(f"GARDEN grove paused guest and host {poses}")
                grove_command("Resume")
            elif phase == 11:
                if remaining != 0 or paused:
                    return False
                original = now
            elif phase == 12:
                assert remaining == 0 and not paused and opening > 107.8 and abs(bridge) < .2, poses
                if now - original < 1.2:
                    return False
                ue.log(f"GARDEN grove paid and blocked guest and host {poses}")
                grove_command("Clear")
            elif phase == 13:
                if remaining != -1 or not all(hunters) or abs(opening) > .2 or abs(bridge + 64) > .2:
                    return False
                assert not any(blocked), units_at_grove
                original = hunters
                start_age = now
            elif phase == 14:
                assert remaining == -1 and abs(opening) < .2 and abs(bridge + 64) < .2, poses
                if now - start_age < .8:
                    return False
                ue.log(f"GARDEN grove single hunter at exit guest and host {hunters}")
                grove_command("Hit")
            elif phase == 15:
                if not all(all(p[1]) for p in poses):
                    return False
                ue.log(f"GARDEN grove bark cracked guest and host {poses}")
                grove_command("Destroy")
                start_age = now
            elif phase == 16:
                if not all(wrecks):
                    return False
                assert not any(group[0].get_editor_property("hidden") for group in wrecks)
                lifetimes = [w.get_game_time_since_creation() + w.get_life_span() for group in wrecks for w in group]
                assert all(abs(t - 1.8) < .15 for t in lifetimes), lifetimes
                ue.log(f"GARDEN grove remnants guest and host {lifetimes}")
            elif phase == 17:
                assert now - start_age < 3, (poses, wrecks)
                if any(poses) or any(wrecks):
                    return False
                ue.log("GARDEN PIE passed, private grove production, single delivery, shared damage and wreck cleanup")
                return True
    elif pen_test:
        center = ue.Vector(-100, -11400, 0)
        pcs = [guest, host]

        def pen_command(action):
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.BeastPenProbe " + action, host)

        def pen_pose(pc):
            sites = [b for b in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmBuilding)
                     if b.actor_has_tag("EMR_B07_Mesh") and not b.get_editor_property("hidden")
                     and (b.get_actor_location() - center).length() < 5]
            if not sites:
                return None
            meshes = sites[0].get_components_by_class(ue.StaticMeshComponent)

            def part(name):
                mesh, = [m for m in meshes if m.component_has_tag("Pen" + name)]
                return mesh

            return (part("Brace").is_visible(), part("Brace").get_editor_property("relative_location").z,
                    part("Inner").get_editor_property("relative_location").x,
                    part("Outer").get_editor_property("relative_location").x,
                    part("Roof").get_editor_property("relative_scale3d").z)

        def delivered(pc):
            point = center + ue.Vector(0, 650, 0)
            return sum(1 for unit in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)
                       if unit.actor_has_tag("EMR_U07_Mesh") and not unit.get_editor_property("hidden")
                       and (unit.get_actor_location() - point).length() < 10)

        if phase == 5:
            pen_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
        else:
            poses = [pen_pose(pc) for pc in pcs]
            remains = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "PenRemnant")) for pc in pcs]
            assert time.monotonic() - start_age < 50, (phase, poses, remains)
            if phase < 15 and not all(poses):
                assert phase == 6, (phase, poses)
                return False
            if poses[1]:
                fitting, height, inner, outer, roof = poses[1]
                assert not fitting and abs(inner) < .1 and abs(outer) < .1, poses
            if phase == 6:
                if poses[0][4] < .99:
                    return False
                pen_command("Queue")
            elif phase == 7:
                if not poses[0][0] or poses[0][1] > 244:
                    return False
                pen_command("Pause")
                original = time.monotonic()
            elif phase == 8:
                if time.monotonic() - original < .5:
                    return False
                home = poses[0][1]
                original = time.monotonic()
            elif phase == 9:
                assert poses[0][0] and abs(poses[0][1] - home) < .1, poses
                if time.monotonic() - original < .6:
                    return False
                ue.log(f"GARDEN pen paused guest and host {poses}")
                pen_command("Resume")
            elif phase == 10:
                if abs(poses[0][1] - home) < 9:
                    return False
                assert poses[0][0]
                ue.log(f"GARDEN pen resumed {poses}")
            elif phase == 11:
                if poses[0][2] < 270:
                    return False
                assert abs(poses[0][3]) < .1 and not poses[0][0], poses
                ue.log(f"GARDEN pen inner {poses}")
            elif phase == 12:
                if poses[0][3] > -315:
                    return False
                assert not delivered(guest) and poses[0][2] > 315, poses
                original = time.monotonic()
            elif phase == 13:
                assert not delivered(guest) and poses[0][2] > 315 and poses[0][3] < -315, poses
                if time.monotonic() - original < 1.2:
                    return False
                ue.log(f"GARDEN pen blocked {poses}")
                pen_command("Clear")
            elif phase == 14:
                if abs(poses[0][3]) > .1 or delivered(guest) != 1:
                    return False
                assert abs(poses[0][2]) < .1
                ue.log(f"GARDEN pen rider at exit {delivered(guest)}")
                pen_command("Destroy")
            elif phase == 15:
                if remains != [1, 1]:
                    return False
                ue.log(f"GARDEN pen remains {remains}")
            elif phase == 16:
                if any(remains) or any(poses):
                    return False
                ue.log("GARDEN PIE passed, guest pen production private and destruction witnessed")
                return True
    elif forge_test:
        center = ue.Vector(-100, -11400, 0)
        pcs = [guest, host]

        def forge_command(action):
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.SpiritForgeProbe " + action, host)

        def forge_pose(pc):
            sites = [b for b in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmBuilding)
                     if b.actor_has_tag("TAI_B07_Mesh") and not b.get_editor_property("hidden")
                     and (b.get_actor_location() - center).length() < 5]
            if not sites:
                return None
            meshes = sites[0].get_components_by_class(ue.StaticMeshComponent)

            def part(name):
                mesh, = [m for m in meshes if m.component_has_tag("Forge" + name)]
                return mesh

            return (part("Fire").is_visible(), part("Billet").is_visible(),
                    part("Hammer").get_editor_property("relative_location").z,
                    part("Door0").get_editor_property("relative_rotation").yaw,
                    part("Wing1").get_editor_property("relative_scale3d").z)

        def delivered(pc):
            point = center + ue.Vector(0, 650, 0)
            return sum(1 for unit in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)
                       if unit.actor_has_tag("TAI_U07_Mesh") and not unit.get_editor_property("hidden")
                       and (unit.get_actor_location() - point).length() < 10)

        if phase == 5:
            forge_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
        else:
            poses = [forge_pose(pc) for pc in pcs]
            remains = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "ForgeRemnant")) for pc in pcs]
            assert time.monotonic() - start_age < 50, (phase, poses, remains)
            if phase < 12 and not all(poses):
                assert phase == 6, (phase, poses)
                return False
            if poses[1]:
                fire, billet, hammer, gate, wing = poses[1]
                assert not fire and not billet and abs(gate) < .1 and 302 < hammer < 306, poses
            if phase == 6:
                if poses[0][4] < .99:
                    return False
                forge_command("Queue")
            elif phase == 7:
                if not all(poses[0][:2]) or poses[0][2] > 250:
                    return False
                ue.log(f"GARDEN forge stroke guest and host {poses}")
                forge_command("Pause")
            elif phase == 8:
                if poses[0][0] or not poses[0][1]:
                    return False
                ue.log(f"GARDEN forge paused {poses}")
                forge_command("Resume")
            elif phase == 9:
                if not poses[0][0]:
                    return False
                ue.log(f"GARDEN forge resumed {poses}")
            elif phase == 10:
                if poses[0][3] < 85:
                    return False
                assert not any(poses[0][:2]) and not delivered(guest)
                ue.log(f"GARDEN forge gate {poses}")
                forge_command("Clear")
            elif phase == 11:
                if poses[0][3] > .1 or delivered(guest) != 1:
                    return False
                ue.log(f"GARDEN forge rider at exit {delivered(guest)}")
                forge_command("Destroy")
            elif phase == 12:
                if remains != [1, 1]:
                    return False
                ue.log(f"GARDEN forge remains {remains}")
            elif phase == 13:
                if any(remains) or any(poses):
                    return False
                ue.log("GARDEN PIE passed, guest forge production private and destruction witnessed")
                return True
    elif elder_test:
        center = ue.Vector(0, -11500, 0)
        pcs = [guest, host]

        def elder_command(action):
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.ScriptureHallProbe " + action, host)

        def elder_pose(pc):
            sites = [b for b in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmBuilding)
                     if b.actor_has_tag("EMR_B06_Mesh") and not b.get_editor_property("hidden")
                     and (b.get_actor_location() - center).length() < 5]
            if not sites:
                return None
            meshes = sites[0].get_components_by_class(ue.StaticMeshComponent)

            def part(name):
                item, = [m for m in meshes if m.component_has_tag("Elder" + name)]
                return item

            width = part("RollR").get_editor_property("relative_location").y
            assert abs(width + part("RollL").get_editor_property("relative_location").y) < .2
            return width, part("Map").is_visible(), part("TableL").get_editor_property("relative_scale3d").z

        if phase == 5:
            elder_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
        else:
            poses = [elder_pose(pc) for pc in pcs]
            remains = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "ElderRemnant")) for pc in pcs]
            assert time.monotonic() - start_age < 55, (phase, poses, remains)
            if phase < 11 and not all(poses):
                assert phase == 6, (phase, poses)
                return False
            if poses[1]:
                assert poses[1][0] < 19 and not poses[1][1] and host.observed_studies() == 0, poses
            if phase == 6:
                if poses[0][2] < .99:
                    return False
                assert not poses[0][1]
                elder_command("Study")
            elif phase == 7:
                if poses[0][0] < 62:
                    return False
                assert poses[0][1] and poses[0][0] < 164, poses
                elder_command("Pause")
                original = None
            elif phase == 8:
                now = time.monotonic()
                if original is None or abs(original[0] - poses[0][0]) > .2:
                    original = poses[0][0], now
                    return False
                if now - original[1] < .55:
                    return False
                assert poses[0][1] and poses[0][0] < 177, poses
                ue.log(f"GARDEN elder paused guest and host {poses}")
                elder_command("Resume")
            elif phase == 9:
                if poses[0][0] < 177:
                    return False
                ue.log(f"GARDEN elder open guest and host {poses}")
            elif phase == 10:
                if poses[0][1]:
                    return False
                assert guest.observed_studies() == 1 and poses[0][0] < 19, poses
                ue.log(f"GARDEN elder study complete {poses}")
                elder_command("Destroy")
            elif phase == 11:
                if remains != [1, 1]:
                    return False
                ue.log(f"GARDEN elder wrecks {remains}")
            elif phase == 12:
                if any(remains) or any(poses):
                    return False
                ue.log("GARDEN PIE passed, guest chart private through pause, completion and loss")
                return True
    elif hall_test:
        center = ue.Vector(0, -11500, 0)
        pcs = [guest, host]

        def hall_command(action):
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.ScriptureHallProbe " + action, host)

        def hall_pose(pc):
            sites = [b for b in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmBuilding)
                     if b.actor_has_tag("TAI_B06_Mesh") and not b.get_editor_property("hidden")
                     and (b.get_actor_location() - center).length() < 5]
            if not sites:
                return None
            meshes = sites[0].get_components_by_class(ue.StaticMeshComponent)

            def scale(tag):
                mesh, = [m for m in meshes if m.component_has_tag(tag)]
                return mesh.get_editor_property("relative_scale3d").z

            return scale("HallBlind"), scale("HallScroll0"), scale("HallScroll1"), scale("HallRoof2")

        if phase == 5:
            hall_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
        else:
            poses = [hall_pose(pc) for pc in pcs]
            remains = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "HallRemnant")) for pc in pcs]
            assert time.monotonic() - start_age < 55, (phase, poses, remains)
            if phase < 12 and not all(poses):
                assert phase == 6, (phase, poses)
                return False
            if poses[1]:
                assert min(poses[1][:3]) > .99, poses
            if phase == 6:
                if poses[0][3] < .99:
                    return False
                assert min(poses[0][:3]) > .99
                hall_command("Study")
            elif phase == 7:
                if poses[0][0] > .11:
                    return False
                ue.log(f"GARDEN hall open guest and host {poses}")
                hall_command("Pause")
            elif phase == 8:
                if not .54 < poses[0][0] < .56:
                    return False
                ue.log(f"GARDEN hall paused {poses}")
                hall_command("Resume")
            elif phase == 9:
                if poses[0][0] > .11:
                    return False
                ue.log(f"GARDEN hall resumed {poses}")
            elif phase == 10:
                if max(poses[0][1:3]) > .14:
                    return False
                assert guest.observed_studies() == 1
                ue.log(f"GARDEN hall wound scrolls {poses}")
            elif phase == 11:
                if min(poses[0][:3]) < .99:
                    return False
                hall_command("Destroy")
            elif phase == 12:
                if remains != [1, 1]:
                    return False
                ue.log(f"GARDEN hall remains {remains}")
            elif phase == 13:
                if any(remains) or any(poses):
                    return False
                ue.log("GARDEN PIE passed, guest hall research private, both saw destruction")
                return True
    elif nether_stele_test:
        center = ue.Vector(-100, -11400, 0)
        pcs = (guest, host)
        now = ue.GameplayStatics.get_time_seconds(host.get_world())

        def stele_command(action, pc=host):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.NetherSteleProbe " + action, pc)
            assert ue.SystemLibrary.get_console_variable_int_value("Realm.NetherSteleResult") == 1, (phase, action, pc)

        def stele_view(pc):
            stele_command("Read", pc)
            return tuple(ue.SystemLibrary.get_console_variable_int_value("Realm.NetherStele" + key)
                         for key in ("HP", "Contact"))

        def stele(pc):
            sites = [b for b in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmBuilding)
                     if b.actor_has_tag("NGT_B10_Mesh") and (b.get_actor_location() - center).length() < 1]
            assert len(sites) <= 1
            return sites[0] if sites else None

        def contacts(pc):
            return [round((u.get_actor_location() - center).x) for u in
                    ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)
                    if u.actor_has_tag("FED_U01_Mesh") and not u.get_editor_property("hidden")
                    and (u.get_actor_location() - center - ue.Vector(1200, 0, 0)).length() < 2]

        def part(site, name):
            mesh, = [m for m in site.get_components_by_class(ue.StaticMeshComponent)
                     if m.component_has_tag("NetherStele" + name)]
            return mesh

        def height(site, name):
            return part(site, name).get_editor_property("relative_scale3d").z

        def roll(site, name):
            return part(site, name).get_editor_property("relative_rotation").roll

        def borders(site):
            pair = [part(site, name) for name in ("BorderL", "BorderR")]
            assert pair[0].is_visible() == pair[1].is_visible()
            if not pair[0].is_visible():
                return 0
            a, b = [m.get_editor_property("relative_scale3d") for m in pair]
            assert (a - b).length() < .01 and abs(a.x - a.y) < .01 and abs(a.z - 1) < .01
            assert .149 <= a.x <= 1.001
            return a.x

        def yaw(site):
            mirror, light = [part(site, name) for name in ("Mirror", "Light")]
            sensor = part(site, "Base").get_socket_location("Sensor")
            assert (sensor - center - ue.Vector(0, 0, 575)).length() < 1
            assert all(m.is_visible() and (m.get_world_location() - sensor).length() < 1 for m in (mirror, light))
            a, b = mirror.get_world_rotation().yaw, light.get_world_rotation().yaw
            assert abs((a - b + 180) % 360 - 180) < .1, (a, b)
            return a

        def ribbons(site):
            left, right = [roll(site, n) for n in ("RibbonL", "RibbonR")]
            assert all(part(site, n).is_visible() for n in ("RibbonL", "RibbonR"))
            assert abs(left + right) < .1, (left, right)
            return abs(right)

        if phase == 5:
            stele_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            original = {"shaft": False, "wings": False, "peak": [0, 0], "spread": [], "hit": set(), "flick": set()}
            start_age = now
        else:
            age = now - start_age
            own, remote = [stele_view(pc) for pc in pcs]
            sites = [stele(pc) for pc in pcs]
            assert age < 6, (phase, own, remote, sites, original)
            if sites[1]:
                assert not borders(sites[1]), ("enemy boundary marks", phase, remote)
            if phase < 15:
                if not sites[0] or not sites[1] or not own[0] or not remote[0]:
                    assert phase == 6, (phase, own, remote, sites)
                    return False
                assert not sites[0].get_editor_property("hidden")
                spread = borders(sites[0])
                if phase <= 7 or phase == 9:
                    assert not spread, ("unselected boundary marks", phase, spread)
                if phase < 13:
                    assert own[0] == 1450 and remote[0] in (1450, -1), (own, remote)
            if phase == 6:
                site = sites[0]
                stone, left, right = [height(site, n) for n in ("Stone", "WingL", "WingR")]
                head = part(site, "Head").get_world_location().z
                if .1 < stone < .9:
                    original["shaft"] = True
                    assert max(left, right) < .1 and 23 < head < 457
                    assert not any(part(site, n).is_visible() for n in ("RibbonL", "RibbonR"))
                if .12 < min(left, right) < .88:
                    original["wings"] = True
                    assert stone > .99 and abs(head - 457) < 1
                if age < 2.15:
                    return False
                assert original["shaft"] and original["wings"] and min(stone, left, right) > .99
                assert abs(head - 457) < 1 and abs(left - right) < .01
                assert own == remote == (1450, 1200) and all(contacts(pc) == [1200] for pc in pcs), (own, remote)
                assert guest.get_selection_count() == 0
                original["yaw"] = [yaw(site) for site in sites]
                start_age = now
            elif phase == 7:
                for i, site in enumerate(sites):
                    original["peak"][i] = max(original["peak"][i], ribbons(site))
                if age < 1.4:
                    return False
                rates = [((yaw(s) - before + 180) % 360 - 180) / age for s, before in zip(sites, original["yaw"])]
                assert all(abs(rate - 57) < 2 for rate in rates), rates
                assert all(5.5 < peak < 6.1 for peak in original["peak"]), original
                ue.log(f"GARDEN stele sensor degrees/s {rates}, ribbon peaks {original['peak']}, contact at 1200 cm")
                select(center)
                start_age = now
            elif phase == 8:
                assert guest.get_selection_count() == 1
                if not spread:
                    assert age < .1
                    return False
                if original["spread"]:
                    assert spread >= original["spread"][-1]
                original["spread"].append(spread)
                if spread < .999:
                    return False
                assert original["spread"][0] < .4 and .36 < age < .6 and len(original["spread"]) > 2, original
                ue.log(f"GARDEN stele owner border {original['spread'][0]:.3f} to {spread:.3f} in {age:.3f}s, host hidden")
                pixel = screen(center)
                guest.select_screen(pixel, pixel, True, False)
                assert guest.get_selection_count() == 0
                stele_command("Withdraw")
                start_age = now
            elif phase == 9:
                if age < .3:
                    return False
                assert own == (1450, 0) and remote == (1450, 1201), (own, remote)
                assert not contacts(guest) and contacts(host) == [1201]
                ue.log("GARDEN stele deselected, concealed truck lost at 1201 cm while host retained sight")
                select(center)
                stele_command("Blind")
                start_age = now
            elif phase == 10:
                if age < .6:
                    return False
                assert spread > .99 and own == (1450, 0) and remote == (-1, 1201), (spread, own, remote)
                assert sites[1].get_editor_property("hidden")
                ue.log("GARDEN stele owner reselected, host remembered position only")
                stele_command("Observe")
                start_age = now
            elif phase == 11:
                if remote[0] == -1 or sites[1].get_editor_property("hidden"):
                    return False
                assert spread > .99 and not own[1] and remote[1] == 1201
                stele_command("Return")
                start_age = now
            elif phase == 12:
                if own[1] != 1200 or remote[1] != 1200:
                    return False
                assert spread > .99 and all(contacts(pc) == [1200] for pc in pcs)
                ue.log("GARDEN stele host visibility restored, guest rediscovered concealed truck at 1200 cm")
                stele_command("Hit")
                start_age = now
            elif phase == 13:
                assert spread > .99
                for i, site in enumerate(sites):
                    if abs(roll(site, "Stone")) > .5:
                        original["hit"].add(i)
                    if ribbons(site) > 6.2:
                        original["flick"].add(i)
                if age < .9:
                    return False
                assert own == remote == (1050, 1200) and len(original["hit"]) == len(original["flick"]) == 2, original
                assert all(abs(roll(site, "Stone")) < .1 and ribbons(site) < 6.1 for site in sites)
                ue.log("GARDEN stele both shafts and ribbons reacted and settled at 1050 HP")
            elif phase == 14:
                assert guest.get_selection_count() == 1 and spread > .99
                stele_command("Destroy")
                start_age = now
            else:
                shells = [ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "NetherSteleRemnant") for pc in pcs]
                assert age < 4 and all(len(group) <= 1 for group in shells), (phase, shells)
                if phase == 15:
                    fallen = []
                    for group in shells:
                        if not group:
                            continue
                        wreck, = group
                        assert (wreck.get_actor_location() - center).length() < 1
                        assert not any(part(wreck, n).is_visible() for n in
                                       ("Light", "RibbonL", "RibbonR", "BorderL", "BorderR"))
                        head, mirror = [part(wreck, n) for n in ("Head", "Mirror")]
                        if height(wreck, "Stone") > .35 or head.get_editor_property("relative_location").z > 240:
                            continue
                        # Mirror retains its own yaw, so compare its tilted axis with the crown's.
                        offset = mirror.get_world_location() - head.get_world_location()
                        assert abs(roll(wreck, "Head")) > 20 and abs(offset.length() - 118) < 1, offset
                        assert (offset - head.get_up_vector() * 118.).length() < 1, offset
                        assert (offset - mirror.get_up_vector() * 118.).length() < 1, offset
                        fallen.append(roll(wreck, "Head"))
                    if len(fallen) < 2:
                        return False
                    ue.log(f"GARDEN stele both remnants dark, crown and mirror fell {fallen}")
                else:
                    if any(sites) or any(shells):
                        return False
                    assert guest.get_selection_count() == 0 and own == (0, 0) and remote == (0, 1200)
                    assert not contacts(guest) and contacts(host) == [1200]
                    ue.log("GARDEN PIE passed, nether stele detection boundary, private selection, fog, impact and cleanup")
                    return True
    elif migration_test:
        center = ue.Vector(-100, -11400, 0)
        pcs = [guest, host]

        def camp_command(action):
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.MigrationCampProbe " + action, host)

        def camp_pose(pc):
            sites = [b for b in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmBuilding)
                     if b.actor_has_tag("EMR_B10_Mesh") and not b.get_editor_property("hidden")
                     and (b.get_actor_location() - center).length() < 1]
            if not sites:
                return None
            site, = sites
            meshes = site.get_components_by_class(ue.StaticMeshComponent)

            def part(name):
                mesh, = [m for m in meshes if m.component_has_tag("MigrationCamp" + name)]
                return mesh

            watch = part("Watch")
            sensor = part("Base").get_socket_location("Sensor")
            ribbons = [part("RibbonL"), part("RibbonR")]
            return dict(yaw=watch.get_world_rotation().yaw, gap=(watch.get_world_location() - sensor).length(),
                        ready=watch.is_visible() and all(r.is_visible() for r in ribbons),
                        spread=[r.get_editor_property("relative_scale3d").x for r in ribbons],
                        heights=[r.get_world_location().z for r in ribbons])

        def contact_distances(pc):
            workers = ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)
            return [(u.get_actor_location() - center).length() for u in workers if u.actor_has_tag("FED_U01_Mesh")
                    and (u.get_actor_location() - center - ue.Vector(1200, 0, 0)).length() < 10]

        if phase == 5:
            camp_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
        else:
            poses = [camp_pose(pc) for pc in pcs]
            remains = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "MigrationCampRemnant"))
                       for pc in pcs]
            age = time.monotonic() - start_age
            assert age < 24, (phase, poses, remains, [contact_distances(pc) for pc in pcs])
            if phase <= 10 and not all(poses):
                return False
            if 6 < phase <= 9:
                assert all(abs(x - .28) < .01 for x in poses[1]["spread"]), poses
            if phase == 6:
                if age < 2.5 or not all(p["ready"] and p["gap"] < 1 for p in poses):
                    return False
                assert all(abs(x - .28) < .01 for p in poses for x in p["spread"]), poses
                assert guest.get_selection_count() == 0
                original = poses
            elif phase == 7:
                turns = [abs((p["yaw"] - before["yaw"] + 180) % 360 - 180) for p, before in zip(poses, original)]
                if min(turns) < 12:
                    return False
                distances = contact_distances(guest)
                assert len(distances) == 1 and abs(distances[0] - 1200) < .5, distances
                ue.log(f"GARDEN migration camp turns {turns}, guest detected worker at {distances} cm")
                select(center)
            elif phase == 8:
                if min(poses[0]["spread"]) < .99:
                    return False
                ue.log(f"GARDEN migration camp guest selection and host {poses}")
                pixel = screen(center)
                guest.select_screen(pixel, pixel, True, False)
                assert guest.get_selection_count() == 0
                camp_command("Withdraw")
            elif phase == 9:
                if contact_distances(guest) or max(poses[0]["spread"]) > .29:
                    return False
                distances = contact_distances(host)
                assert len(distances) == 1 and abs(distances[0] - 1201) < .5, distances
                assert all(abs(x - .28) < .01 for x in poses[0]["spread"]), poses
                ue.log(f"GARDEN migration camp resealed flags and guest lost worker at {distances} cm")
                original = poses
                camp_command("Hit")
            elif phase == 10:
                if not all(z < z0 - 10 for p, before in zip(poses, original)
                           for z, z0 in zip(p["heights"], before["heights"])):
                    return False
                ue.log(f"GARDEN migration camp damaged ribbons {poses}")
                select(center)
                camp_command("Destroy")
            elif phase == 11:
                if remains != [1, 1]:
                    return False
                ue.log(f"GARDEN migration camp remains {remains}")
            elif phase == 12:
                if any(remains) or any(poses):
                    return False
                assert guest.get_selection_count() == 0
                ue.log("GARDEN PIE passed, guest camp selection private, both saw damage and destruction")
                return True
    elif wind_test:
        center = ue.Vector(0, -11500, 0)
        pcs = [guest, host]

        def wind_command(action):
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.WindTreeProbe " + action, host)

        def wind_pose(pc):
            sites = [b for b in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmBuilding)
                     if b.actor_has_tag("EMR_B09_Mesh") and not b.get_editor_property("hidden")
                     and (b.get_actor_location() - center).length() < 5]
            if not sites:
                return None
            meshes = sites[0].get_components_by_class(ue.StaticMeshComponent)

            def part(name):
                mesh, = [m for m in meshes if m.component_has_tag("Wind" + name)]
                return mesh

            muzzle = part("Grip").get_socket_location("Muzzle") - center
            grip = part("Grip").get_world_location()
            nock = part("Arrow").get_world_location()
            return (muzzle.y, muzzle.z, (nock - grip).length(), part("Arrow").is_visible())

        if phase == 5:
            wind_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
            original = [False, False]
        else:
            poses = [wind_pose(pc) for pc in pcs]
            remains = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "WindRemnant")) for pc in pcs]
            assert time.monotonic() - start_age < 24, (phase, poses, remains)
            if phase == 6:
                for i, pose in enumerate(poses):
                    if pose and pose[0] > 140 and pose[1] > 530 and pose[2] > 125 and pose[3] and not original[i]:
                        original[i] = True
                        ue.log(f"GARDEN wind {['guest', 'host'][i]} aim {pose}")
                if not all(original):
                    return False
                wind_command("Withdraw")
                start_age = time.monotonic()
            elif phase == 7:
                if time.monotonic() - start_age < 1.3 or not all(poses):
                    return False
                assert all(abs(p[0]) < 1 and abs(p[1]-440) < .2 and abs(p[2]-80) < .2 and p[3] for p in poses), poses
                ue.log(f"GARDEN wind reset {poses}")
                wind_command("Destroy")
            elif phase == 8:
                if remains != [1, 1]:
                    return False
                ue.log(f"GARDEN wind remains {remains}")
            elif phase == 9:
                if any(remains) or any(poses):
                    return False
                ue.log("GARDEN PIE passed, guest wind tree and host saw aim, withdrawal and destruction")
                return True
    elif thunder_test:
        center = ue.Vector(0, -11500, 0)
        pcs = [guest, host]

        def thunder_command(action):
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.ThunderArrayProbe " + action, host)

        def thunder_pose(pc):
            sites = [b for b in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmBuilding)
                     if b.actor_has_tag("TAI_B09_Mesh") and not b.get_editor_property("hidden")
                     and (b.get_actor_location() - center).length() < 5]
            if not sites:
                return None
            meshes = sites[0].get_components_by_class(ue.StaticMeshComponent)

            def part(name):
                mesh, = [m for m in meshes if m.component_has_tag("Thunder" + name)]
                return mesh

            muzzle = part("Spindle").get_socket_location("Muzzle") - center
            tips = [part(f"Needle{i}").get_socket_location("Tip") - center for i in range(6)]
            return (muzzle.y, sum(tip.y for tip in tips)/6,
                    sum((tip.x**2 + tip.y**2)**.5 for tip in tips)/6)

        if phase == 5:
            thunder_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
            original = [False, False]
        else:
            poses = [thunder_pose(pc) for pc in pcs]
            remains = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "ThunderRemnant")) for pc in pcs]
            assert time.monotonic() - start_age < 24, (phase, poses, remains)
            if phase == 6:
                for i, pose in enumerate(poses):
                    if pose and pose[0] > 115 and pose[1] > 80 and not original[i]:
                        original[i] = True
                        ue.log(f"GARDEN thunder {['guest', 'host'][i]} aim {pose}")
                if not all(original):
                    return False
                thunder_command("Withdraw")
                start_age = time.monotonic()
            elif phase == 7:
                if time.monotonic() - start_age < 1.3 or not all(poses):
                    return False
                assert all(abs(p[0]) < 1 and 110 < p[2] < 155 for p in poses), poses
                ue.log(f"GARDEN thunder upright {poses}")
                thunder_command("Destroy")
            elif phase == 8:
                if remains != [1, 1]:
                    return False
                ue.log(f"GARDEN thunder remains {remains}")
            elif phase == 9:
                if any(remains) or any(poses):
                    return False
                ue.log("GARDEN PIE passed, guest thunder array and host saw aim, withdrawal and destruction")
                return True
    elif soul_spire_test:
        center = ue.Vector(0, -11500, 0)
        edge = center + ue.Vector(0, 2300, 1200)
        turned = center + ue.Vector(900, 1750, 1200)
        near = center + ue.Vector(0, 950, 1200)
        pcs = (guest, host)
        now = ue.GameplayStatics.get_time_seconds(host.get_world())

        def spire_command(action, pc=host):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.SoulSpireProbe " + action, pc)
            assert ue.SystemLibrary.get_console_variable_int_value("Realm.SoulSpireResult") == 1, (phase, action, pc)

        def spire_view(pc):
            spire_command("Read", pc)
            return tuple(ue.SystemLibrary.get_console_variable_int_value("Realm.SoulSpire" + key)
                         for key in ("HP", "Drone", "Truck", "Canopy", "Shot"))

        def spire(pc):
            found = [b for b in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmBuilding)
                     if b.actor_has_tag("NGT_B09_Mesh") and not b.get_editor_property("hidden")
                     and (b.get_actor_location() - center).length() < 1]
            assert len(found) <= 1
            return found[0] if found else None

        def part(actor, name):
            mesh, = [m for m in actor.get_components_by_class(ue.StaticMeshComponent)
                     if m.component_has_tag("SoulSpire" + name)]
            return mesh

        def scale(site, key):
            return part(site, key).get_editor_property("relative_scale3d").z

        def fins(site):
            left, right = [part(site, key).get_editor_property("relative_rotation").roll for key in ("FinL", "FinR")]
            assert abs(left + right) < .1, (phase, left, right)
            return right

        def firing(site):
            ray, flare = [part(site, name).is_visible() for name in ("Ray", "Flare")]
            assert ray == flare, (phase, ray, flare)
            return ray

        def idle(site):
            yaw = part(site, "Crown").get_editor_property("relative_rotation").yaw
            pitch = part(site, "Prism").get_editor_property("relative_rotation").pitch
            return not firing(site) and abs(fins(site)) < .1 and abs(yaw) <= 52.1 and -16.1 <= pitch <= -7.9

        def aimed(site, target):
            prism = part(site, "Prism")
            pivot = prism.get_world_location()
            muzzle = prism.get_socket_location("Muzzle")
            distance = (target - pivot).length()
            assert (pivot - center - ue.Vector(0, 0, 600)).length() < 1
            if (muzzle - pivot - (target - pivot) * (260. / distance)).length() > 1:
                return False
            if firing(site):
                assert all((part(site, n).get_world_location() - muzzle).length() < 1 for n in ("Ray", "Flare"))
                assert abs(scale(site, "Ray") * 100 - (target - muzzle).length()) < 1
            return True

        if phase == 5:
            spire_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            original = {"rise": False, "edge": {}, "fast": {}, "reset": {}, "hit": set(), "split": set()}
            start_age = now
        else:
            age = now - start_age
            own, remote = [spire_view(pc) for pc in pcs]
            sites = [spire(pc) for pc in pcs]
            assert age < 8, (phase, own, remote, sites, original)
            assert not remote[3], ("public canopy timer", phase, remote)
            if 7 <= phase < 17:
                assert own[0] == 1000 and remote[2] == 340, (phase, own, remote)
            if phase == 6:
                if not all(sites) or not own[0] or not remote[0]:
                    return False
                rise = scale(sites[0], "Tower")
                original["rise"] |= .06 < rise < .98
                assert abs(part(sites[0], "Crown").get_world_location().z - 21 - 502 * rise) < 1
                assert own == remote == (1000, 255, 340, 0, 0), (own, remote)
                assert not any(firing(site) for site in sites)
                if age < 2:
                    return False
                assert original["rise"] and rise > .99 and all(idle(site) for site in sites)
                ue.log("GARDEN spire ground truck ignored, visible drone safe at 2301 cm")
                spire_command("Edge")
                start_age = now
            elif phase == 7:
                for i, (view, site) in enumerate(zip((own, remote), sites)):
                    if view[4] and firing(site) and aimed(site, edge):
                        assert view[:4] == (1000, 186, 340, 0), view
                        original["edge"][i] = view[4]
                if len(original["edge"]) < 2:
                    return False
                assert original["edge"][0] == original["edge"][1]
                ue.log(f"GARDEN spire 2300 cm air hit on both seats, 255 to 186 HP, drone {original['edge'][0]}")
                spire_command("Turn")
            elif phase == 8:
                assert age < .9 and own[1] == remote[1] == 186, (age, own, remote)
                if not all(aimed(site, turned) and fins(site) > 5 for site in sites):
                    return False
                ue.log("GARDEN spire both followed the moving drone in one volley")
                spire_command("LoseSight")
                start_age = now
            elif phase == 9:
                if not own[1] and age > .18:
                    assert not own[4] and idle(sites[0]), (own, age)
                if age < 1.35:
                    return False
                assert own == (1000, 0, 340, 0, 0) and remote == (1000, 186, 340, 0, 0), (own, remote)
                assert all(idle(site) for site in sites)
                ue.log("GARDEN spire lost guest spotter inside range, no continued aim or damage")
                spire_command("Spot")
                start_age = now
            elif phase == 10:
                if not all(v[1] == 117 and v[4] == original["edge"][0] for v in (own, remote)):
                    return False
                if not all(firing(site) and aimed(site, turned) for site in sites):
                    return False
                spire_command("Outside")
                start_age = now
            elif phase == 11:
                if age < .3:
                    return False
                assert own == remote == (1000, 117, 340, 0, 0) and all(idle(site) for site in sites), (own, remote)
                if age < 1.35:
                    return False
                ue.log("GARDEN spire reacquired at 117 HP then reset on crossing 2300 cm")
                spire_command("Blind")
                start_age = now
            elif phase == 12:
                if remote[0] != -1 or sites[1] or own[2]:
                    return False
                assert remote == (-1, 117, 340, 0, 0)
                spire_command("Edge")
                start_age = now
            elif phase == 13:
                assert sites[1] is None and remote == (-1, remote[1], 340, 0, 0), remote
                if own[1] == 48 and own[4] and firing(sites[0]) and aimed(sites[0], edge):
                    original["hidden"] = own[4]
                if not own[3] or remote[1]:
                    return False
                assert own[1] == 0 and 90 <= own[3] <= 100 and original["hidden"] == original["edge"][0]
                ue.log(f"GARDEN spire live kill, guest canopy {own[3]}, host retained only a position {remote}")
                spire_command("Return")
                start_age = now
            elif phase == 14:
                if not all(sites):
                    return False
                for i, (view, site) in enumerate(zip((own, remote), sites)):
                    if firing(site) and aimed(site, near) and view[4]:
                        assert view[:3] == (1000, 186, 340) and view[4] != original["hidden"], view
                        original["fast"].setdefault(i, (now, view[4]))
                if len(original["fast"]) < 2:
                    return False
                assert original["fast"][0][1] == original["fast"][1][1] and 0 < own[3] < 90
            elif phase == 15:
                for i, site in enumerate(sites):
                    elapsed = now - original["fast"][i][0]
                    if elapsed > .3 and abs(fins(site)) < .2:
                        original["reset"].setdefault(i, elapsed)
                if len(original["reset"]) < 2:
                    return False
                first, second = [original["reset"][i] for i in range(2)]
                assert .35 < first < .66 and first + .05 < second < .85, original
                ue.log(f"GARDEN spire fin recovery guest {first:.3f}s vs host {second:.3f}s, timers {own[3]}/{remote[3]}")
                spire_command("Outside")
                start_age = now
            elif phase == 16:
                if age < .35:
                    return False
                assert own == (1000, remote[1], 340, own[3], 0) and remote[1] in (186, 117), (own, remote)
                assert all(idle(site) for site in sites)
                if own[3]:
                    return False
                assert 2.8 < age < 4.4, age
                ue.log(f"GARDEN spire canopy expired, drone {remote[1]} HP, untouched truck {remote[2]} HP")
                spire_command("Hit")
                start_age = now
            elif phase == 17:
                for i, site in enumerate(sites):
                    if abs(part(site, "Tower").get_editor_property("relative_rotation").roll) > .5:
                        original["hit"].add(i)
                if age < 1:
                    return False
                assert len(original["hit"]) == 2 and own[0] == remote[0] == 600
                assert all(abs(part(site, "Tower").get_editor_property("relative_rotation").roll) < .1 for site in sites)
                ue.log("GARDEN spire both towers shook and settled at 600 HP")
                spire_command("Destroy")
                start_age = now
            else:
                shells = [ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "SoulSpireRemnant") for pc in pcs]
                assert age < 4 and all(len(group) <= 1 for group in shells), (phase, shells)
                if phase == 18:
                    for i, group in enumerate(shells):
                        if not group:
                            continue
                        wreck, = group
                        assert (wreck.get_actor_location() - center).length() < 1 and not firing(wreck)
                        tip = part(wreck, "Tip").get_editor_property("relative_location")
                        if tip.x > 15 and tip.z > 150 and abs(fins(wreck)) < 1:
                            original["split"].add(i)
                    if not all(shells) or any(scale(g[0], "Tower") > .06 for g in shells):
                        return False
                    assert len(original["split"]) == 2
                    assert all(abs(fins(g[0]) + 65) < .1 and not part(g[0], "Prism").is_visible() for g in shells)
                    ue.log("GARDEN spire both tips broke away before fins folded and towers sank")
                else:
                    if any(sites) or any(shells):
                        return False
                    assert own[0] == remote[0] == 0 and remote[2] == 340
                    ue.log("GARDEN PIE passed, soul spire air hit, ground exclusion, moving aim, fog, private canopy and cleanup")
                    return True
    elif bone_watch_test:
        center = ue.Vector(0, -11500, 0)
        pcs = (guest, host)
        now = ue.GameplayStatics.get_time_seconds(host.get_world())

        def watch_command(action, pc=host):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.SwordWardProbe " + action, pc)

        def health(pc):
            watch_command("Read", pc)
            return tuple(ue.SystemLibrary.get_console_variable_int_value("Realm.Bone" + key + "HP")
                         for key in ("Watch", "Truck", "Drone"))

        def part(actor, name):
            mesh, = [m for m in actor.get_components_by_class(ue.StaticMeshComponent) if m.component_has_tag("BoneWatch" + name)]
            return mesh

        def watch(pc):
            found = [b for b in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmBuilding)
                     if b.actor_has_tag("NGT_B05_Mesh") and not b.get_editor_property("hidden")
                     and (b.get_actor_location() - center).length() < 1]
            assert len(found) <= 1
            return found[0] if found else None

        def loaded(site):
            dart = part(site, "Spike")
            return (dart.is_visible() and (dart.get_editor_property("relative_location") - ue.Vector(55, 0, 50)).length() < 1
                    and abs(part(site, "JawL").get_editor_property("relative_location").y + 76) < 1
                    and abs(part(site, "JawR").get_editor_property("relative_location").y - 76) < 1)

        if phase == 5:
            watch_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            original = set()
            start_age = now
        else:
            sites = [watch(pc) for pc in pcs]
            age = now - start_age
            assert age < 15, (phase, sites, original)
            if phase == 6:
                for label, site in zip(("guest", "host"), sites):
                    if not site or label in original:
                        continue
                    tip = part(site, "Rack").get_socket_location("Muzzle") - center
                    dart = part(site, "Spike")
                    shot = dart.get_world_location() - center
                    left, right = [part(site, n).get_editor_property("relative_location").y for n in ("JawL", "JawR")]
                    if dart.is_visible() and shot.y > 310 and abs(left + 40) < 3 and abs(right - 40) < 3:
                        assert (tip - ue.Vector(0, 168, 174)).length() < 2 and abs(shot.z - 174) < 2 and abs(shot.x) < 2, (tip, shot)
                        original.add(label)
                        ue.log(f"GARDEN bone watch {label} clamp {left:.1f}/{right:.1f} muzzle {tip} flight {shot}")
                if len(original) != 2:
                    return False
            elif phase == 7:
                if not all(site and loaded(site) for site in sites):
                    return False
                views = [health(pc) for pc in pcs]
                if views[0] != views[1]:
                    return False
                tower, truck, drone = views[0]
                assert tower == 820 and 0 < truck < 5000 and (5000 - truck) % 35 == 0 and drone == 255, views
                ue.log(f"GARDEN bone watch both reloaded, tower/truck/drone {views}")
                original = views[0]
                watch_command("Withdraw")
                start_age = now
            elif phase == 8:
                if age < .4:
                    return False
                assert all(site and loaded(site) for site in sites), sites
                if age < 1.4:
                    return False
                assert all(abs(part(b, "Rack").get_editor_property("relative_rotation").yaw) <= 26 for b in sites)
                truck, = [u for u in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmUnit)
                          if u.actor_has_tag("BoneWatchTestTarget")]
                assert (truck.get_actor_location() - center - ue.Vector(0, 2250, 0)).length() < 1
                assert health(host) == original, original
                start_age = now
            elif phase == 9:
                assert all(site and loaded(site) for site in sites), sites
                if age < 1.25:
                    return False
                assert health(host) == original and health(guest)[::2] == (820, 255), original
                ue.log(f"GARDEN bone watch truck at 2250 cm, no further shots, host HP {original}")
                watch_command("Hit")
                original = set()
                start_age = now
            elif phase == 10:
                for label, site in zip(("guest", "host"), sites):
                    angles = [part(site, n).get_editor_property("relative_rotation").roll for n in ("RibL", "RibR")]
                    if min(map(abs, angles)) > .5 and label not in original:
                        original.add(label)
                        ue.log(f"GARDEN bone watch {label} hit, ribs {angles}")
                if len(original) != 2 or age < .9:
                    return False
                assert all(health(pc)[::2] == (420, 255) for pc in pcs)
                assert all(abs(part(b, n).get_editor_property("relative_rotation").roll) < .1
                           for b in sites for n in ("RibL", "RibR"))
                ue.log("GARDEN bone watch both at 420 HP, ribs settled")
                watch_command("Destroy")
            else:
                shells = [ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "BoneWatchRemnant") for pc in pcs]
                assert all(len(group) <= 1 for group in shells)
                if phase == 11:
                    if not all(shells):
                        return False
                    fallen = []
                    for wreck, in shells:
                        assert (wreck.get_actor_location() - center).length() < 1
                        assert not any(part(wreck, n).is_visible() for n in ("Heart", "Spike"))
                        height = part(wreck, "Rack").get_editor_property("relative_location").z
                        left, right = [part(wreck, n).get_editor_property("relative_location").y for n in ("RibL", "RibR")]
                        if height >= 90 or left >= -120 or right <= 120:
                            return False
                        fallen.append((height, left, right))
                    ue.log(f"GARDEN bone watch guest/host fallen rack and split ribs {fallen}")
                else:
                    if any(shells) or any(sites):
                        return False
                    assert health(guest)[0] == 0 and health(host)[::2] == (0, 255)
                    ue.log("GARDEN PIE passed, bone watch aimed, clamped, fired, reloaded, stopped on withdrawal and cleared on both peers")
                    return True
    elif vine_test:
        center = ue.Vector(0, -11500, 0)
        pcs = [guest, host]

        def tower_command(action):
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.SwordWardProbe " + action, host)

        if phase == 5:
            tower_command("Stage")
            original = set()
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
        else:
            assert time.monotonic() - start_age < 24, (phase, original)
            for i, pc in enumerate(pcs):
                sites = [b for b in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmBuilding)
                         if b.actor_has_tag("EMR_B05_Mesh") and not b.get_editor_property("hidden")
                         and (b.get_actor_location() - center).length() < 5]
                remains = ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "VineRemnant")
                assert len(sites) <= 1 and len(remains) <= 1
                if sites:
                    pieces = sites[0].get_components_by_class(ue.StaticMeshComponent)

                    def part(name):
                        piece, = [m for m in pieces if m.component_has_tag("Vine" + name)]
                        return piece

                    tip = part("Stock").get_socket_location("Muzzle") - center
                    bolt = part("Bolt")
                    slide = bolt.get_editor_property("relative_location").x + 78
                    draw = part("String").get_editor_property("relative_scale3d").x
                    if slide > 460 and bolt.is_visible() and draw < .32 and tip.y > 178 and abs(tip.z - 159) < 1:
                        original.add((i, "shot"))
                    if (i, "shot") in original and abs(slide) < 1 and bolt.is_visible() and draw > .99:
                        original.add((i, "ready"))
                if remains:
                    original.add((i, "fallen"))
                elif not sites and (i, "fallen") in original:
                    original.add((i, "gone"))
            if phase == 6 and all((i, "ready") in original for i in range(2)):
                ue.log("GARDEN vine guest and host observed shot and redraw")
                tower_command("Destroy")
            elif phase == 7 and all((i, "gone") in original for i in range(2)):
                ue.log("GARDEN PIE passed, both saw bolt flight, redraw and wreck cleanup")
                return True
            else:
                return False
    elif ward_test:
        center = ue.Vector(0, -11500, 0)
        pcs = [guest, host]

        def ward_command(action):
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.SwordWardProbe " + action, host)

        def blades(pc):
            sites = [b for b in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmBuilding)
                     if b.actor_has_tag("TAI_B05_Mesh") and not b.get_editor_property("hidden")
                     and (b.get_actor_location() - center).length() < 5]
            if not sites:
                return None
            meshes = sites[0].get_components_by_class(ue.StaticMeshComponent)
            base, = [m for m in meshes if m.component_has_tag("WardBase")]
            travel = [m.get_editor_property("relative_location").x for m in meshes
                      if any(m.component_has_tag(f"WardBlade{i}") for i in range(3))]
            assert len(travel) == 3
            return min(travel), max(travel), base.get_socket_location("Muzzle") - center

        if phase == 5:
            ward_command("Stage")
            original = set()
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
        else:
            poses = [blades(pc) for pc in pcs]
            remains = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "WardRemnant")) for pc in pcs]
            assert time.monotonic() - start_age < 20, (phase, poses, remains, original)
            if phase == 6:
                for label, pose in zip(("guest", "host"), poses):
                    if pose and pose[0] > 540 and label not in original:
                        assert pose[2].y > 180 and abs(pose[2].x) < 2 and abs(pose[2].z - 154) < 1, pose
                        original.add(label)
                        ue.log(f"GARDEN ward {label} volley {pose}")
                if len(original) < 2:
                    return False
            elif phase == 7:
                if not all(p and p[1] < 1 for p in poses):
                    return False
                ue.log(f"GARDEN ward docked {poses}")
                ward_command("Destroy")
            elif phase == 8:
                if remains != [1, 1]:
                    return False
                ue.log(f"GARDEN ward remains {remains}")
            elif phase == 9:
                if any(remains) or any(poses):
                    return False
                ue.log("GARDEN PIE passed, guest ward and host saw volley, return and destruction")
                return True
    elif branch_test:
        center = ue.Vector(-100, -11400, 0)
        pcs = [guest, host]

        def branch_command(action):
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.BranchSanctumProbe " + action, host)

        def branch_pose(pc):
            sites = [b for b in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmBuilding)
                     if b.actor_has_tag("TAI_B10_Mesh") and not b.get_editor_property("hidden")
                     and (b.get_actor_location() - center).length() < 5]
            if not sites:
                return None
            meshes = sites[0].get_components_by_class(ue.StaticMeshComponent)

            def piece(name):
                part, = [m for m in meshes if m.component_has_tag("Branch" + name)]
                return part

            gap = (piece("DoorR").get_editor_property("relative_location").y
                   - piece("DoorL").get_editor_property("relative_location").y)
            return (piece("Seal").is_visible(), gap, piece("Progress").is_visible(),
                    piece("Banner").is_visible(), piece("Chamber").get_editor_property("relative_scale3d").z)

        if phase == 5:
            branch_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
        else:
            poses = [branch_pose(pc) for pc in pcs]
            remains = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "BranchRemnant")) for pc in pcs]
            assert time.monotonic() - start_age < 28, (phase, poses, remains)
            if poses[1]:
                assert not poses[1][0] and poses[1][1] > 225 and not poses[1][2], poses
            if phase <= 9 and not all(poses):
                return False
            if phase == 6:
                if not all(p[3] and p[4] > .99 for p in poses):
                    return False
                assert not poses[0][0] and poses[0][1] > 225 and not poses[0][2], poses
                branch_command("Start")
            elif phase == 7:
                if not poses[0][0]:
                    return False
                ue.log(f"GARDEN branch formation guest and host {poses}")
                branch_command("Retreat")
            elif phase == 8:
                if poses[0][0] or poses[0][1] > 119 or not poses[0][2]:
                    return False
                ue.log(f"GARDEN branch private screens {poses}")
                branch_command("Interrupt")
            elif phase == 9:
                if not poses[0][0] or poses[0][1] < 225 or poses[0][2]:
                    return False
                ue.log(f"GARDEN branch reopens {poses}")
                branch_command("Destroy")
            elif phase == 10:
                if remains != [1, 1]:
                    return False
                ue.log(f"GARDEN branch remains {remains}")
            elif phase == 11:
                if any(remains) or any(poses):
                    return False
                ue.log("GARDEN PIE passed, guest branch privacy and witnessed destruction")
                return True
    elif circle_test:
        center = ue.Vector(-100, -11400, 0)
        pcs = [guest, host]

        def circle_command(action):
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.SpiritCircleProbe " + action, host)

        def circle_pose(pc):
            sites = [b for b in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmBuilding)
                     if b.actor_has_tag("TAI_B04_Mesh") and not b.get_editor_property("hidden")
                     and (b.get_actor_location() - center).length() < 5]
            if not sites:
                return None
            meshes = sites[0].get_components_by_class(ue.StaticMeshComponent)

            def piece(name, i):
                part, = [m for m in meshes if m.component_has_tag(f"Circle{name}{i}")]
                return part

            lit = sum(piece("Light", i).is_visible() for i in range(3))
            screens = [piece("Screen", i).get_editor_property("relative_scale3d").z for i in range(3)]
            return lit, min(screens), max(screens)

        if phase == 5:
            circle_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
        else:
            poses = [circle_pose(pc) for pc in pcs]
            remains = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "CircleRemnant")) for pc in pcs]
            assert time.monotonic() - start_age < 28, (phase, poses, remains)
            if poses[1]:
                assert poses[1][0] == 0 and poses[1][2] < 1.01, poses
            if phase <= 9 and not all(poses):
                return False
            if phase == 6:
                assert poses[0][0] == 0 and poses[0][2] < 1.01, poses
                circle_command("Start")
            elif phase == 7:
                if poses[0][0] != 3:
                    return False
                ue.log(f"GARDEN circle formation guest and host {poses}")
                circle_command("Retreat")
            elif phase == 8:
                if poses[0][0] or poses[0][1] < 5.95:
                    return False
                ue.log(f"GARDEN circle private screens {poses}")
                circle_command("Interrupt")
            elif phase == 9:
                if poses[0][0] != 3 or poses[0][2] > 1.01:
                    return False
                ue.log(f"GARDEN circle reopens {poses}")
                circle_command("Destroy")
            elif phase == 10:
                if remains != [1, 1]:
                    return False
                ue.log(f"GARDEN circle remains {remains}")
            elif phase == 11:
                if any(remains) or any(poses):
                    return False
                ue.log("GARDEN PIE passed, guest circle privacy and witnessed destruction")
                return True
    elif dragon_test:
        center = ue.Vector(-100, -11400, 0)
        pcs = [guest, host]

        def sample_dragon(pc, action):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.DragonProbe " + action, pc)
            return ue.SystemLibrary.get_console_variable_int_value("Realm.DragonSample")

        def clouds(pc):
            return [m for unit in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)
                    if unit.actor_has_tag("TAI_U15_Mesh") and not unit.get_editor_property("hidden")
                    and (unit.get_actor_location() - center).length() < 1300
                    for m in unit.get_components_by_class(ue.StaticMeshComponent) if m.component_has_tag("DragonCloud") and m.is_visible()]

        if phase == 5:
            sample_dragon(host, "Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
            original = [0, 0]
        else:
            if phase == 8 and time.monotonic() - start_age < 4.5:
                return False
            flags = [sample_dragon(pc, "Read") for pc in pcs]
            pieces = [clouds(pc) for pc in pcs]
            counts = [len(group) for group in pieces]
            remains = [sum(a.actor_has_tag("TAI_U15") for a in ue.GameplayStatics.get_all_actors_with_tag(
                pc.get_world(), "SkyDragonRemnant")) for pc in pcs]
            assert time.monotonic() - start_age < 19, (phase, flags, counts, original, remains)
            assert not flags[1] & 4, flags
            if phase == 6:
                if flags != [1, 0]:
                    return False
                sample_dragon(host, "Observe")
            elif phase == 7:
                for i, count in enumerate(counts):
                    original[i] |= flags[i]
                    if count == 7:
                        original[i] |= 32
                if original != [111, 107]:
                    return False
                ue.log(f"GARDEN dragon witnessed heading, seven clouds, slow and damage {original}")
            elif phase == 8:
                if flags != [69, 65] or any(counts):
                    return False
                ue.log(f"GARDEN dragon slow expired, cooldown private {flags}")
                sample_dragon(host, "Destroy")
            elif phase == 9:
                if remains != [1, 1]:
                    return False
                ue.log(f"GARDEN dragon remains {remains}")
            else:
                if any(remains) or any(counts) or any(mask & 1 for mask in flags):
                    return False
                ue.log("GARDEN PIE passed, dragon breath, slow and cleanup")
                return True
    elif lord_test:
        center = ue.Vector(-100, -11400, 0)
        pcs = [guest, host]

        def sample_lord(pc, action):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.LordProbe " + action, pc)
            return ue.SystemLibrary.get_console_variable_int_value("Realm.LordSample")

        def wings(pc):
            return [m for unit in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)
                    if unit.actor_has_tag("TAI_U14_Mesh") and not unit.get_editor_property("hidden")
                    and (unit.get_actor_location() - center).length() < 500
                    for m in unit.get_components_by_class(ue.StaticMeshComponent) if m.component_has_tag("TaixuWing")]

        if phase == 5:
            sample_lord(host, "Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
            original = [0, 0]
        else:
            if phase == 8 and time.monotonic() - start_age < 7.5:
                return False
            flags = [sample_lord(pc, "Read") for pc in pcs]
            pieces = [wings(pc) for pc in pcs]
            counts = [len(group) for group in pieces]
            remains = [sum(a.actor_has_tag("TAI_U14") for a in ue.GameplayStatics.get_all_actors_with_tag(
                pc.get_world(), "TaixuInfantryRemnant")) for pc in pcs]
            assert time.monotonic() - start_age < 19, (phase, flags, counts, original, remains)
            assert not flags[1] & 4, flags
            spans = [(g[0].get_socket_location("WingTip") - g[1].get_socket_location("WingTip")).length()
                     if len(g) == 2 else 0 for g in pieces]
            if phase == 6:
                if counts != [2, 2] or any(f & 7 != 1 for f in flags) or max(spans) > 110:
                    return False
                sample_lord(host, "Ascend")
            elif phase == 7:
                for i, span in enumerate(spans):
                    original[i] |= flags[i]
                    if 455 < span < 485 and flags[i] & 2:
                        original[i] |= 32
                if original != [111, 107]:
                    return False
                ue.log(f"GARDEN lord wings, shot and damage observed {original}, spans {spans}")
            elif phase == 8:
                if [f & 7 for f in flags] != [5, 1] or not all(95 < s < 102 for s in spans):
                    return False
                ue.log(f"GARDEN lord recovered, cooldown private {flags}, spans {spans}")
                sample_lord(host, "Destroy")
            elif phase == 9:
                if remains != [1, 1]:
                    return False
                ue.log(f"GARDEN lord remains {remains}")
            else:
                if any(remains) or any(counts) or any(mask & 1 for mask in flags):
                    return False
                ue.log("GARDEN PIE passed, lord wings, combat, expiry and cleanup")
                return True
    elif master_test:
        center = ue.Vector(-100, -11400, 0)
        pcs = [guest, host]

        def sample_master(pc, action):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.MasterProbe " + action, pc)
            return ue.SystemLibrary.get_console_variable_int_value("Realm.MasterSample")

        def disks(pc):
            return [m for unit in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)
                    if unit.actor_has_tag("TAI_U13_Mesh") and not unit.get_editor_property("hidden")
                    and (unit.get_actor_location() - center).length() < 500
                    for m in unit.get_components_by_class(ue.StaticMeshComponent) if m.component_has_tag("TaixuJewel")]

        if phase == 5:
            sample_master(host, "Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
            original = [0, 0]
        else:
            flags = [sample_master(pc, "Read") for pc in pcs]
            pieces = [disks(pc) for pc in pcs]
            counts = [len(group) for group in pieces]
            remains = [sum(a.actor_has_tag("TAI_U13") for a in ue.GameplayStatics.get_all_actors_with_tag(
                pc.get_world(), "TaixuInfantryRemnant")) for pc in pcs]
            assert time.monotonic() - start_age < 16, (phase, flags, counts, original, remains)
            assert not flags[1] & 12, flags
            if phase == 6:
                if flags != [65, 65] or counts != [1, 1]:
                    return False
                ue.log(f"GARDEN master opening strike 500 to 442 {flags}")
                sample_master(host, "Storm")
            elif phase == 7:
                for i, group in enumerate(pieces):
                    original[i] |= flags[i] & 31
                    if any(m.get_world_location().z > 285 for m in group):
                        original[i] |= 32
                if original != [63, 51]:
                    return False
                ue.log(f"GARDEN master storm witnessed, elevated disk, damage and private cooldown {original}")
            elif phase == 8:
                if flags != [29, 17] or counts != [1, 1] or any(group[0].get_world_location().z > 165 for group in pieces):
                    return False
                ue.log(f"GARDEN master recovered with formation active {flags}")
                sample_master(host, "Destroy")
            elif phase == 9:
                if remains != [1, 1]:
                    return False
                ue.log(f"GARDEN master remains {remains}")
            else:
                if any(remains) or any(counts) or any(mask & 1 for mask in flags):
                    return False
                ue.log("GARDEN PIE passed, master cast, recovery and cleanup")
                return True
    elif shade:
        center = ue.Vector(-100, -11400, 0)
        pcs = [guest, host]

        def shadow(pc, action):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.ShadeProbe " + action, pc)
            return ue.SystemLibrary.get_console_variable_int_value("Realm.ShadeSample")

        def blades(pc):
            return [m for unit in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)
                    if unit.actor_has_tag("TAI_U12_Mesh") and not unit.get_editor_property("hidden")
                    and (unit.get_actor_location() - center).length() < 500
                    for m in unit.get_components_by_class(ue.StaticMeshComponent) if m.component_has_tag("TaixuBlade")]

        if phase == 5:
            shadow(host, "Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
            original = [False, False]
        else:
            flags = [shadow(pc, "Read") for pc in pcs]
            pieces = [blades(pc) for pc in pcs]
            counts = [len(group) for group in pieces]
            remains = [sum(a.actor_has_tag("TAI_U12") for a in ue.GameplayStatics.get_all_actors_with_tag(
                pc.get_world(), "TaixuInfantryRemnant")) for pc in pcs]
            assert time.monotonic() - start_age < 16, (phase, flags, counts, original, remains)
            assert not flags[1] & 76 and not flags[0] & 80, flags
            if phase == 6:
                if flags != [1, 1] or counts != [2, 2]:
                    return False
                shadow(host, "Hide")
            elif phase == 7:
                if flags != [15, 0] or counts != [2, 0]:
                    return False
                assert not any(remains), remains
                if any(m.get_editor_property("cast_shadow") for m in pieces[0]):
                    return False
                ue.log(f"GARDEN shade hidden, flags {flags}, visible blades {counts}")
                shadow(host, "Scan")
            elif phase == 8:
                if flags != [15, 19] or counts != [2, 2]:
                    return False
                if any(m.get_editor_property("cast_shadow") for group in pieces for m in group):
                    return False
                ue.log(f"GARDEN shade detected, no sword shadows {flags}")
                shadow(host, "Attack")
            elif phase == 9:
                for i, group in enumerate(pieces):
                    original[i] |= any(m.get_world_location().y > center.y + 550 for m in group)
                if flags != [41, 49] or not all(original) or counts != [2, 2]:
                    return False
                assert all(m.get_editor_property("cast_shadow") for group in pieces for m in group)
                ue.log(f"GARDEN shade revealed, both see blades in flight and injured scout {flags}")
                shadow(host, "Destroy")
            elif phase == 10:
                if remains != [1, 1]:
                    return False
                ue.log(f"GARDEN shade visible remains {remains}")
            else:
                if any(remains) or any(counts) or any(mask & 1 for mask in flags):
                    return False
                ue.log("GARDEN PIE passed, shade concealment, detection, attack and cleanup")
                return True
    elif sky_junk:
        center = ue.Vector(-100, -11400, 0)
        pcs = [guest, host]

        def ship_probe(pc, action):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.SkyJunkProbe " + action, pc)
            return ue.SystemLibrary.get_console_variable_int_value("Realm.SkyJunkSample")

        def covers(pc):
            return [part for actor in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)
                    if actor.actor_has_tag("TAI_U11_Mesh") and (actor.get_actor_location() - center).length() < 1300
                    for part in actor.get_components_by_class(ue.StaticMeshComponent) if part.component_has_tag("JunkLid")]

        if phase == 5:
            ship_probe(host, "Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
            original = [0, 0]
        else:
            flags = [ship_probe(pc, "Read") for pc in pcs]
            lids = [covers(pc) for pc in pcs]
            assert time.monotonic() - start_age < 12, (phase, flags, original)
            assert not flags[1] & 2 and not any(mask & 8 for mask in flags), flags
            if phase == 6:
                if flags != [1, 1] or any(len(group) != 3 for group in lids):
                    return False
                ship_probe(host, "Cast")
            elif phase == 7:
                for i, group in enumerate(lids):
                    original[i] |= flags[i]
                    if sum(abs(m.get_editor_property("relative_rotation").pitch) > 65 for m in group) == 3:
                        original[i] |= 16
                if original != [23, 21]:
                    return False
                ue.log(f"GARDEN sky junk north volley and all three shutters {original}")
            elif phase == 8:
                if flags != [3, 1] or any(len(group) != 3 for group in lids):
                    return False
                if any(abs(m.get_editor_property("relative_rotation").pitch) > 1 for group in lids for m in group):
                    return False
                ue.log(f"GARDEN sky junk shutter closure and private cooldown {flags}")
                ship_probe(host, "Destroy")
            else:
                counts = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "SkyJunkRemnant")) for pc in pcs]
                if phase == 9:
                    if counts != [1, 1]:
                        return False
                    ue.log(f"GARDEN sky junk wrecks {counts}")
                else:
                    if any(counts) or any(lids) or any(flags):
                        return False
                    ue.log("GARDEN PIE passed, sky junk volley, visibility and cleanup")
                    return True
    elif herbalist:
        center = ue.Vector(-100, -11400, 0)
        pcs = [guest, host]

        def medicine(pc, action):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.HerbalistProbe " + action, pc)
            return ue.SystemLibrary.get_console_variable_int_value("Realm.HerbalistSample")

        def dose(pc):
            return next((part for actor in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)
                         if actor.actor_has_tag("TAI_U09_Mesh") and (actor.get_actor_location() - center).length() < 100
                         for part in actor.get_components_by_class(ue.StaticMeshComponent)
                         if part.component_has_tag("TaixuPill")), None)

        if phase == 5:
            medicine(host, "Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
            original = [0, 0]
        else:
            flags = [medicine(pc, "Read") for pc in pcs]
            pills = [dose(pc) for pc in pcs]
            assert time.monotonic() - start_age < 12, (phase, flags, original)
            assert not flags[1] & 8, flags
            if phase == 6:
                if flags != [3, 3] or not all(pills):
                    return False
                assert not any(p.is_visible() for p in pills)
                medicine(host, "Cast")
            elif phase == 7:
                for i, pill in enumerate(pills):
                    original[i] |= flags[i]
                    if pill and pill.is_visible() and pill.get_world_location().y > center.y + 190:
                        original[i] |= 32
                if original != [63, 55]:
                    return False
                ue.log(f"GARDEN medicine both see one patient, 460 HP and pill in flight {original}")
            elif phase == 8:
                if flags != [15, 7] or not all(pills) or any(p.is_visible() for p in pills):
                    return False
                ue.log(f"GARDEN medicine cue cleared, private cooldown {flags}")
                medicine(host, "Destroy")
            else:
                counts = [sum(a.actor_has_tag("TAI_U09") for a in ue.GameplayStatics.get_all_actors_with_tag(
                    pc.get_world(), "TaixuInfantryRemnant")) for pc in pcs]
                if phase == 9:
                    if counts != [1, 1]:
                        return False
                    ue.log(f"GARDEN medicine remnants {counts}")
                else:
                    if any(counts) or any(pills) or flags != [6, 6]:
                        return False
                    ue.log("GARDEN PIE passed, herbalist dose, seat visibility and cleanup")
                    return True
    elif taixu_riders:
        center = ue.Vector(-100, -11400, 0)
        pcs = [guest, host]

        def rider_probe(pc, action):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.RiderProbe " + action, pc)
            return ue.SystemLibrary.get_console_variable_int_value("Realm.RiderSample")

        def rider_part(pc, unit_tag, tag):
            actors = ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)
            return next((m for unit in actors if unit.actor_has_tag(unit_tag)
                         and (unit.get_actor_location() - center).length() < 1800
                         for m in unit.get_components_by_class(ue.StaticMeshComponent)
                         if m.component_has_tag(tag)), None)

        if phase == 5:
            rider_probe(host, "Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
            original = [False, False]
        else:
            flags = [rider_probe(pc, "Read") for pc in pcs]
            assert time.monotonic() - start_age < 14, (phase, flags, original)
            assert not flags[1] & 48, flags
            tips = [rider_part(pc, "TAI_U07_Mesh", "RiderCharge") for pc in pcs]
            boards = [rider_part(pc, "TAI_U10_Mesh", "RiderBoard") for pc in pcs]
            if phase < 10 and not all(tips + boards):
                return False
            if phase == 6:
                if not all(mask & 3 == 3 for mask in flags):
                    return False
                assert not any(m.is_visible() for m in tips)
                rider_probe(host, "Cast")
            elif phase == 7:
                if flags[0] & 63 != 63 or flags[1] & 15 != 15 or not all(m.is_visible() for m in tips):
                    return False
                for index, board in enumerate(boards):
                    original[index] |= abs(board.get_editor_property("relative_rotation").roll) > 26
                    assert abs(board.get_world_location().z - 1212) < 10
                    assert abs(tips[index].get_owner().get_actor_location().y - (center.y + 800)) < 1
                if not all(original):
                    return False
                ue.log(f"GARDEN riders both see dash, armed blade, evasion and private cooldowns {flags}")
                rider_probe(host, "Targets")
                original = [False, False]
            elif phase == 8:
                for index, mask in enumerate(flags):
                    original[index] |= bool(mask & 64)
                if not all(original) or any(m.is_visible() for m in tips) or any(mask & 4 for mask in flags):
                    return False
                ue.log(f"GARDEN sword hit spent on both seats {flags}")
            elif phase == 9:
                if any(mask & 8 for mask in flags) or any(abs(m.get_editor_property("relative_rotation").roll) > 2 for m in boards):
                    return False
                assert flags[0] & 48 == 48
                ue.log(f"GARDEN both guards level after evasion {flags}")
                rider_probe(host, "Destroy")
            else:
                counts = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "SwordRiderRemnant"))
                          for pc in pcs]
                original = counts
                if phase == 10:
                    if counts != [2, 2]:
                        return False
                    ue.log(f"GARDEN visible sword rider remnants {counts}")
                else:
                    if any(counts) or any(flags) or any(tips + boards):
                        return False
                    ue.log("GARDEN PIE passed, taixu riders dash, guard stance and loss cleanup")
                    return True
    elif emerald_elites:
        center = ue.Vector(-100, -11400, 0)
        pcs = [guest, host]

        def elite_probe(pc, action):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.EliteProbe " + action, pc)
            return ue.SystemLibrary.get_console_variable_int_value("Realm.EliteSample")

        def elite_parts(pc, tag):
            return [m for a in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)
                    if (a.get_actor_location() - center).length() < 1550 and not a.get_editor_property("hidden")
                    for m in a.get_components_by_class(ue.StaticMeshComponent)
                    if m.component_has_tag("Elite" + tag) and m.is_visible()]

        if phase == 5:
            elite_probe(host, "Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
            original = [0, 0]
        else:
            flags = [elite_probe(pc, "Read") for pc in pcs]
            assert time.monotonic() - start_age < 22, (phase, flags, original)
            cooldowns = 32 | 64 | 128
            private = cooldowns | 4096 | 8192
            assert not flags[1] & private, flags
            if phase == 6:
                if flags != [1, 1]:
                    return False
                ue.log("GARDEN both see hunter before concealment")
            elif phase == 7:
                if flags != [257, 0] or [len(elite_parts(pc, "Body")) for pc in pcs] != [1, 0]:
                    return False
                ue.log(f"GARDEN concealed hunter only visible to guest {flags}")
                elite_probe(host, "Reveal")
            elif phase == 8:
                if flags != [15, 15] or any(len(elite_parts(pc, "Body")) != 4 for pc in pcs):
                    return False
                ue.log(f"GARDEN fire reveals hunter {flags}")
                elite_probe(host, "Cast")
            elif phase == 9:
                for i, pc in enumerate(pcs):
                    if flags[i] == (15 | 512 | 1024 | 2048 | (0 if i else private)):
                        original[i] |= 1
                    if any(m.get_world_location().z > 165 for m in elite_parts(pc, "ForeFootL")):
                        original[i] |= 2
                    if any(abs(m.get_editor_property("relative_rotation").roll) > 25 for m in elite_parts(pc, "BoughL")):
                        original[i] |= 4
                    if any(m.get_editor_property("relative_scale3d").z > 1.3 for m in elite_parts(pc, "VineL")):
                        original[i] |= 8
                if original != [15, 15]:
                    return False
                ue.log(f"GARDEN shared vines, stomp and shelter with private timers {flags}")
            elif phase == 10:
                if flags != [15 | cooldowns | 2048 | 8192, 15 | 2048]:
                    return False
                ue.log(f"GARDEN only shelter remains {flags}")
            elif phase == 11:
                if flags != [15 | cooldowns, 15]:
                    return False
                ue.log(f"GARDEN shelter expires {flags}")
                elite_probe(host, "Destroy")
            else:
                counts = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "EmeraldEliteRemnant"))
                          for pc in pcs]
                original = counts
                if phase == 12:
                    if counts != [4, 4]:
                        return False
                    ue.log(f"GARDEN fallen elites {counts}")
                else:
                    if any(counts) or any(flags):
                        return False
                    ue.log("GARDEN PIE passed, emerald elites visibility, skills and cleanup")
                    return True
    elif emerald_mounts:
        center = ue.Vector(-100, -11400, 0)
        pcs = [guest, host]

        def mount_probe(pc, action):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.MountProbe " + action, pc)
            return ue.SystemLibrary.get_console_variable_int_value("Realm.MountSample")

        def mount_bodies(pc):
            return sorted([m for a in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)
                           if (a.get_actor_location() - center).length() < 1550 and not a.get_editor_property("hidden")
                           for m in a.get_components_by_class(ue.StaticMeshComponent)
                           if m.component_has_tag("MountBody") and m.is_visible()],
                          key=lambda m: m.get_owner().get_actor_location().x)

        if phase == 5:
            mount_probe(host, "Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
            original = [0, 0]
        else:
            flags = [mount_probe(pc, "Read") for pc in pcs]
            assert time.monotonic() - start_age < 14, (phase, flags, original)
            assert not flags[1] & 56 and not any(f & 1024 for f in flags), flags
            if phase == 6:
                if flags != [7, 7] or any(len(mount_bodies(pc)) != 3 for pc in pcs):
                    return False
                mount_probe(host, "Cast")
                ue.log(f"GARDEN emerald mounts visible {flags}")
            elif phase == 7:
                for i, pc in enumerate(pcs):
                    bodies = mount_bodies(pc)
                    if flags[i] == (455 if i else 511):
                        original[i] |= 1
                    if len(bodies) == 3:
                        if bodies[2].get_world_location().z < 1130:
                            original[i] |= 2
                        if bodies[1].get_editor_property("relative_rotation").roll > 15:
                            original[i] |= 4
                if original != [7, 7]:
                    return False
                ue.log(f"GARDEN shared rush, bank and dive, private cooldowns {flags}")
                mount_probe(host, "Hit")
            elif phase == 8:
                if flags != [639, 583]:
                    return False
                ue.log(f"GARDEN both shields 80 and dive cue expired {flags}")
            elif phase == 9:
                if flags != [63, 7] or any(len(mount_bodies(pc)) != 3 for pc in pcs):
                    return False
                ue.log(f"GARDEN rush and shields expired {flags}")
                mount_probe(host, "Destroy")
            else:
                counts = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "EmeraldMountRemnant"))
                          for pc in pcs]
                original = counts
                if phase == 10:
                    if counts != [3, 3]:
                        return False
                    ue.log(f"GARDEN fallen mounts {counts}")
                else:
                    if any(counts) or any(f & 7 for f in flags):
                        return False
                    ue.log("GARDEN PIE passed, emerald mounts abilities and cleanup")
                    return True
    elif night_bone_test:
        center = ue.Vector(-100, -11400, 0)
        pcs = (guest, host)

        def bone_command(action, pc=host):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.NightBoneProbe " + action, pc)
            if action != "Read":
                assert ue.SystemLibrary.get_console_variable_int_value("Realm.BoneCheck") == 1, (phase, action)

        def bone_view(pc):
            bone_command("Read", pc)
            keys = ("Seen", "Shots", "Casts", "SlamCD", "FireCD", "Stun", "Ground", "Air",
                    "Tip", "Edge", "Safe", "Pulses", "Steps", "Lamps", "Error")
            return {key: ue.SystemLibrary.get_console_variable_int_value("Realm.Bone" + key) for key in keys}

        def bone_pose(pc):
            mask = objects = effects = 0
            for unit in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit):
                if unit.get_editor_property("hidden"):
                    continue
                dragon = unit.actor_has_tag("NGT_U15_Mesh")
                if not dragon and not unit.actor_has_tag("NGT_U14_Mesh"):
                    continue
                at = unit.get_actor_location() - center
                if abs(at.x) > 4200 or abs(at.y) > 1500:
                    continue
                bit = 2 if dragon else (4 if at.x < -2400 else 1)
                assert not mask & bit and (pc == guest or bit != 4), (bit, mask, at)
                mask |= bit
                pieces = unit.get_components_by_class(ue.StaticMeshComponent)
                names = (("Neck", "Jaw", "Tail", "TailMid", "TailTip", "RibFront", "RibBack", "FireFront", "FireBack",
                          "WingL", "WingR", "FingerL", "FingerR", "TipL", "TipR") if dragon else
                         ("Spine", "ShoulderL", "ShoulderR", "ArmL", "ArmR", "BracerL", "BracerR",
                          "ThighL", "ThighR", "BootL", "BootR", "Stake"))
                for name in ("Body", "Head") + names:
                    matches = [m for m in pieces if m.component_has_tag("NightBone" + name)]
                    assert len(matches) == 1, (bit, name, len(matches))
                    if name in ("Body", "Head"):
                        assert matches[0].is_visible(), (bit, name)
                if any(m.component_has_tag("NightBoneProjectile") and m.is_visible() for m in pieces):
                    objects |= bit
                cue = "NightBoneBreath" if dragon else "NightBoneSlam"
                if any(m.component_has_tag(cue) and m.is_visible() for m in pieces):
                    effects |= bit
            return mask, objects, effects

        if phase == 5:
            bone_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
            original = [dict(shots=0, objects=0, headings=0, effects=0, stun=False, pulses=[]) for pc in pcs]
        else:
            views = [bone_view(pc) for pc in pcs]
            poses = [bone_pose(pc) for pc in pcs]
            wrecks = [ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "NightBoneRemnant") for pc in pcs]
            counts = [len(group) for group in wrecks]

            def values(key):
                return [v[key] for v in views]

            def ready():
                return values("Seen") == [7, 3] and [p[0] for p in poses] == [7, 3] and values("Safe") == [15, 15]

            assert time.monotonic() - start_age < 45, (phase, views, poses, counts, original)
            assert not any(values("Error")), ("malformed bone data", views)
            assert not (views[1]["SlamCD"] or views[1]["FireCD"] or views[1]["Seen"] & 4), views
            assert all((a.get_actor_location() - center).x > -2400 for a in wrecks[1]), ("unseen loss", counts)
            if phase <= 9:
                assert counts == [0, 0] and not any(values("Lamps")), (views, counts)
            for v, pose, log in zip(views, poses, original):
                log["shots"] |= v["Shots"]
                log["objects"] |= pose[1]
                log["headings"] |= v["Casts"]
                log["effects"] |= pose[2]
                assert not (pose[1] & 4), ("hidden giant attacked", pose)
                if not (v["Ground"] and v["Air"] and v["Tip"] and v["Edge"]):
                    continue
                # Allow new shots in any sample. The breath's first hit also strikes aircraft, ash never does.
                hit = v["Tip"] < 5003
                assert (5001 - v["Ground"] - (85 if hit else 0)) % 127 == 0, v
                assert (5002 - v["Air"] - (185 if hit else 0)) % 179 == 0, v
                if hit:
                    assert 5003 - v["Tip"] == 5004 - v["Edge"] == 185 + 20 * (5 - v["Pulses"]), v
                    assert v["Stun"] == max(0, v["Steps"] - 70), v
                    log["stun"] |= v["Stun"] > 0
                    if not log["pulses"] or log["pulses"][-1] != v["Pulses"]:
                        log["pulses"].append(v["Pulses"])
            if phase == 6:
                if not ready() or not all(s["shots"] == s["objects"] == 3 for s in original):
                    return False
                if any(not (0 < v["Ground"] < 5001 and 0 < v["Air"] < 5002) for v in views):
                    return False
                assert values("Tip") == [5003, 5003] and values("Edge") == [5004, 5004], views
                assert not any(v[k] for v in views for k in ("Casts", "Stun", "Steps", "SlamCD", "FireCD")), views
                assert not any(s["effects"] for s in original), poses
                ue.log(f"GARDEN night bone 14/17 parts, stake 127 and airborne fire 179 {views} {original}")
                bone_command("Cast")
            elif phase == 7:
                if not ready() or not all(s["stun"] for s in original):
                    return False
                if [s["headings"] for s in original] != [7, 3] or [s["effects"] for s in original] != [7, 3]:
                    return False
                assert views[0]["FireCD"] == views[0]["SlamCD"] + 260 == views[0]["Steps"] + 800, views
                ue.log(f"GARDEN night bone slam 300/301 cm, breath 1400/1401 cm and 45 degrees, private timers {views} {original}")
            elif phase == 8:
                if not ready() or any(values("Stun") + values("Casts")) or any(p[2] for p in poses):
                    return False
                assert all(0 < v["Steps"] <= 70 for v in views), views
                ue.log(f"GARDEN night bone stun and headings ended, ash continues {views}")
            elif phase == 9:
                if not ready() or any(values("Steps")):
                    return False
                assert all(s["pulses"] == [5, 4, 3, 2, 1, 0] for s in original), original
                assert values("Tip") == [4718, 4718] and values("Edge") == [4719, 4719], views
                assert 0 < views[0]["SlamCD"] == views[0]["FireCD"] - 260 <= 540, views
                ue.log(f"GARDEN night bone 185 then five ground-only 20 pulses, four controls safe {views} {original}")
                bone_command("Destroy")
            elif phase == 10:
                assert counts[0] <= 3 and counts[1] <= 2 and views[1]["Lamps"] <= 1, (counts, views)
                if counts != [3, 2] or values("Lamps") != [2, 1] or any(values("Seen")) or any(p[0] for p in poses):
                    return False
                for group, expected in zip(wrecks, ((2, 1), (1, 1))):
                    assert tuple(sum(a.actor_has_tag(tag) for a in group) for tag in ("NGT_U14", "NGT_U15")) == expected, group
                bone_command("Verify")
                ue.log(f"GARDEN night bone witnessed wrecks, lamps only for giants {views} {counts}")
            else:
                if any(counts):
                    return False
                assert values("Lamps") == [2, 1] and not any(values("Seen")) and not any(p[0] for p in poses), views
                ue.log("GARDEN PIE passed, night bone shots, slam, breath, five ash pulses, private cooldowns, giant lamps and cleanup")
                return True
    elif night_veil_test:
        center = ue.Vector(-100, -11400, 0)
        pcs = (guest, host)

        def veil_command(action, pc=host):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.NightVeilProbe " + action, pc)
            if action != "Read":
                assert ue.SystemLibrary.get_console_variable_int_value("Realm.VeilCheck") == 1, (phase, action)

        def veil_view(pc):
            veil_command("Read", pc)
            keys = ("Seen", "Cloak", "Field", "Marked", "Recon", "Duration", "BladeCD", "StaffCD", "Scan",
                    "Mage", "Scout", "Rifle", "Shots", "Lamps", "Error")
            return {key: ue.SystemLibrary.get_console_variable_int_value("Realm.Veil" + key) for key in keys}

        def veil_pose(pc):
            mask = objects = 0
            blades = roll = None
            for unit in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit):
                if unit.get_editor_property("hidden"):
                    continue
                knife = unit.actor_has_tag("NGT_U12_Mesh")
                if not knife and not unit.actor_has_tag("NGT_U13_Mesh"):
                    continue
                at = unit.get_actor_location() - center
                if abs(at.x) > 4200 or abs(at.y) > 1300:
                    continue
                bit = 1 if knife else (2 if at.x < 2500 else 4)
                assert not mask & bit and (pc == guest or bit != 4), (bit, mask, at)
                mask |= bit
                pieces = unit.get_components_by_class(ue.StaticMeshComponent)

                def part(name):
                    matches = [m for m in pieces if m.component_has_tag("NightVeil" + name)]
                    assert len(matches) == 1, (bit, name, len(matches))
                    return matches[0]

                for name in ("Body", "Head", "ArmL", "ArmR", "BracerL", "BracerR", "ThighL", "ThighR",
                             "BootL", "BootR", "CloakL", "CloakR"):
                    part(name)
                if part("Projectile").is_visible():
                    objects |= bit
                if knife:
                    blades = sum(part("Blade" + side).is_visible() for side in ("L", "R"))
                else:
                    assert part("Staff").is_visible() and part("Window").is_visible()
                    if bit == 2:
                        roll = part("Window").get_editor_property("relative_rotation").roll
            return mask, blades, roll, objects

        if phase == 5:
            veil_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
            original = [dict(roll=None, idle=0., reverse=0., resume=0., objects=0, shots=0,
                             hp=0, normal=False, weak=False, restored=False) for pc in pcs]
        else:
            views = [veil_view(pc) for pc in pcs]
            poses = [veil_pose(pc) for pc in pcs]
            wrecks = [ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "NightVeilRemnant") for pc in pcs]
            counts = [len(group) for group in wrecks]

            def values(key):
                return [v[key] for v in views]

            def match(host_mask):
                return values("Seen") == [7, host_mask] and [p[0] for p in poses] == [7, host_mask]

            assert time.monotonic() - start_age < 75, (phase, views, poses, counts, original)
            assert not any(values("Error")), ("malformed veil data", views)
            assert not views[0]["Scan"] and not (views[1]["Seen"] & 4), views
            assert not any(views[1][key] for key in ("BladeCD", "StaffCD", "Duration", "Recon")), views
            assert all((a.get_actor_location() - center).x < 2500 for a in wrecks[1]), ("unseen loss", counts)
            if phase <= 11:
                assert counts == [0, 0] and not any(values("Lamps")), ("stealth treated as death", views, counts)
            for view, pose, log in zip(views, poses, original):
                log["shots"] |= view["Shots"]
                log["objects"] |= pose[3]
                assert not (pose[3] & 4), ("distant mage fired", pose)
                if pose[2] is not None:
                    if log["roll"] is not None:
                        delta = (pose[2] - log["roll"] + 180.) % 360. - 180.
                        mode = "idle" if phase == 6 else "reverse" if view["Field"] else "resume"
                        log[mode] += delta
                    log["roll"] = pose[2]
                if view["Mage"] and log["hp"] and view["Mage"] != log["hp"]:
                    damage = log["hp"] - view["Mage"]
                    assert damage in (25, 28), ("unexpected combined rifle damage", damage, view)
                    if phase == 6 and damage == 28:
                        log["normal"] = True
                    if view["Field"] and damage == 25:
                        log["weak"] = True
                    if phase == 11 and not view["Field"] and damage == 28:
                        log["restored"] = True
                log["hp"] = view["Mage"]
                if view["Rifle"]:
                    assert (4002 - view["Rifle"]) % 51 == 0, view
                if view["Scout"]:
                    assert (4001 - view["Scout"]) % 45 == 0, view
                assert view["Marked"] in (0, 1), ("701 cm marked", view)
            if phase == 6:
                if not match(3) or not all(s["normal"] and s["idle"] > 15 and s["objects"] == s["shots"] == 2
                                           for s in original):
                    return False
                assert all(p[1] == 2 for p in poses) and values("Scout") == [4001, 4001], (views, poses)
                assert not any(v[k] for v in views for k in ("Cloak", "Field", "Marked", "BladeCD", "StaffCD", "Scan"))
                ue.log(f"GARDEN night veil idle, 28 damage and staff shots {views} {original}")
                veil_command("Cast")
            elif phase == 7:
                if not match(2) or values("Cloak") != [1, 0] or poses[0][1] != 0:
                    return False
                assert values("Field") == values("Marked") == [1, 1] and poses[1][1] is None, (views, poses)
                assert 0 < views[0]["Recon"] <= 180 and 0 < views[0]["Duration"] <= 160, views
                assert views[0]["BladeCD"] == views[0]["StaffCD"] == views[0]["Duration"] + 540, views
                assert views[0]["Recon"] == views[0]["Duration"] + 20, views
                ue.log(f"GARDEN night veil hidden guest, wither 700/701 cm, timers private {views} {poses}")
                veil_command("Detect")
            elif phase == 8:
                if not match(3) or values("Cloak") != [1, 1] or not all(p[1] == 0 for p in poses):
                    return False
                assert values("Scan") == [0, 1400] and views[0]["Recon"] > 0 and values("Scout") == [4001, 4001], views
                assert values("Field") == values("Marked") == [1, 1], views
                ue.log(f"GARDEN night veil detected without blades or timers at 1250 cm {views} {poses}")
            elif phase == 9:
                if not match(2) or any(values("Scan")):
                    return False
                assert views[0]["Recon"] > 0 and values("Cloak") == [1, 0] and poses[0][1] == 0, (views, poses)
                assert all(s["reverse"] < -180. and s["weak"] for s in original), original
                assert values("Field") == values("Marked") == [1, 1] and values("Scout") == [4001, 4001], views
                ue.log(f"GARDEN night veil scan faded, reversed window and 25 damage {views} {original}")
                veil_command("Approach")
            elif phase == 10:
                if not match(3) or not all(s["shots"] == s["objects"] == 3 for s in original):
                    return False
                if not all(p[1] == 2 for p in poses):
                    return False
                assert not any(values("Cloak") + values("Recon") + values("Scan")), views
                assert views[0]["BladeCD"] > 520 and views[0]["Duration"] > 0 and values("Scout") == [3956, 3956], views
                ue.log(f"GARDEN night veil attack at 1000 cm ended cloak early, both saw blade {views} {poses}")
            elif phase == 11:
                if any(values("Field") + values("Duration") + values("Marked")) or not match(3):
                    return False
                if not all(s["restored"] and s["resume"] > 15. for s in original):
                    return False
                assert 0 < views[0]["BladeCD"] == views[0]["StaffCD"] <= 540, views
                ue.log(f"GARDEN night veil expired, window turns forward, 28 damage restored {views} {original}")
                veil_command("Destroy")
            elif phase == 12:
                assert counts[0] <= 3 and counts[1] <= 2, counts
                if counts != [3, 2] or values("Lamps") != [3, 2] or any(values("Seen")) or any(p[0] for p in poses):
                    return False
                for group, expected in zip(wrecks, ((1, 2), (1, 1))):
                    assert tuple(sum(a.actor_has_tag(tag) for a in group) for tag in ("NGT_U12", "NGT_U13")) == expected, group
                veil_command("Verify")
                ue.log(f"GARDEN night veil distinct lamps and witnessed wrecks {views} {counts}")
            else:
                if any(counts):
                    return False
                assert values("Lamps") == [3, 2] and not any(values("Seen")) and not any(p[0] for p in poses), views
                ue.log("GARDEN PIE passed, night veil concealment, scan, fire, wither, timers, witnessed losses and cleanup")
                return True
    elif night_wings_test:
        center = ue.Vector(-100, -11400, 0)
        pcs = (guest, host)

        def wings_command(action, pc=host):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.NightWingsProbe " + action, pc)
            if action != "Read":
                assert ue.SystemLibrary.get_console_variable_int_value("Realm.WingCheck") == 1, (phase, action)

        def wings_view(pc):
            wings_command("Read", pc)
            keys = ("Seen", "Shots", "Air", "Ground", "Boost", "SpeedCD", "MistCD", "Cast",
                    "Areas", "Steps", "Dark", "Lamps", "Error")
            return {key: ue.SystemLibrary.get_console_variable_int_value("Realm.Wing" + key) for key in keys}

        def wings_pose(pc):
            mask = projectiles = trails = 0
            for unit in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit):
                if unit.get_editor_property("hidden"):
                    continue
                stone = unit.actor_has_tag("NGT_U10_Mesh")
                if not stone and not unit.actor_has_tag("NGT_U11_Mesh"):
                    continue
                at = unit.get_actor_location() - center
                if abs(at.x) > 4100 or abs(at.y) > 1600:
                    continue
                bit = (1 if at.x < 0 else 4) if stone else (8 if at.x < -2400 else 2)
                assert not mask & bit and (pc == guest or bit != 8) and abs(at.z - 1200) < 1, (bit, mask, at)
                mask |= bit
                pieces = unit.get_components_by_class(ue.StaticMeshComponent)

                def part(name):
                    matches = [m for m in pieces if m.component_has_tag("NightWings" + name)]
                    assert len(matches) == 1, (bit, name, len(matches))
                    return matches[0]

                shared = ("Body", "Head", "Tail", "TailTip", "WingL", "WingR", "FingerL", "FingerR")
                unique = ("ArmL", "ArmR", "ClawL", "ClawR") if stone else ("Throat", "Jaw")
                for name in shared + unique:
                    assert part(name).is_visible(), (bit, name, "hidden part")
                if part("Projectile").is_visible():
                    projectiles |= bit
                if stone:
                    left, right = [part("Trail" + side).is_visible() for side in ("L", "R")]
                    assert left == right, ("single wing trail", bit)
                    if left:
                        trails |= bit
            return mask, projectiles, trails

        if phase == 5:
            wings_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
            original = [dict(shots=0, objects=0, heading=0) for pc in pcs]
        else:
            views = [wings_view(pc) for pc in pcs]
            poses = [wings_pose(pc) for pc in pcs]
            wrecks = [ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "NightWingsRemnant") for pc in pcs]
            counts = [len(group) for group in wrecks]

            def values(key):
                return [v[key] for v in views]

            def match(host_mask):
                return values("Seen") == [15, host_mask] and [p[0] for p in poses] == [15, host_mask]

            assert time.monotonic() - start_age < 75, (phase, views, poses, counts, original)
            assert not any(values("Error")), ("malformed wing data", views)
            assert not (views[1]["Seen"] & 8 or views[1]["Areas"] & 2 or views[1]["Cast"] & 8), views
            assert not (views[1]["SpeedCD"] or views[1]["MistCD"]), ("enemy cooldown leaked", views)
            assert all((a.get_actor_location() - center).x > -2400 for a in wrecks[1]), ("unseen loss", counts)
            if phase <= 11:
                assert counts == [0, 0] and not any(values("Lamps")), ("fog treated as death", views, counts)
            for view, pose, log in zip(views, poses, original):
                log["shots"] |= view["Shots"]
                log["objects"] |= pose[1]
                log["heading"] |= view["Cast"]
                assert pose[2] in (0, 1), ("uncast trail", pose)
                if view["Air"] and view["Ground"]:
                    assert (5001 - view["Air"]) % 85 == 0 and (5002 - view["Ground"]) % 130 == 0, view
            if phase == 6:
                if not match(7) or not all(s["shots"] == s["objects"] == 3 for s in original):
                    return False
                if not (0 < views[0]["Air"] < 5001 and 0 < views[0]["Ground"] < 5002):
                    return False
                if any(views[0][key] != views[1][key] for key in ("Air", "Ground")):
                    return False
                assert not any(v[k] for v in views for k in ("Boost", "SpeedCD", "MistCD", "Areas", "Dark", "Cast")), views
                assert not any(p[2] for p in poses), poses
                ue.log(f"GARDEN night wings 12/10 parts, air 85 and ground 130, guest/host {views} {original}")
                wings_command("Cast")
            elif phase == 7:
                if not match(3) or values("Areas") != [3, 1] or values("Dark") != [1, 1]:
                    return False
                if [s["heading"] for s in original] != [10, 2] or not all(p[2] == 1 for p in poses):
                    return False
                assert all(0 < v["Boost"] <= 100 and 0 < v["Steps"] <= 120 for v in views), views
                assert 0 < views[0]["SpeedCD"] <= 440 and 0 < views[0]["MistCD"] <= 600, views
                ue.log(f"GARDEN night wings dual trails and north headings, 600 cm hides 771 cm {views} {poses} {original}")
                wings_command("Exit")
            elif phase == 8:
                if not match(7) or values("Dark") != [0, 0]:
                    return False
                assert values("Areas") == [3, 1] and all(values("Boost")), views
                ue.log(f"GARDEN night wings 601 cm restores sight during nightfall {views}")
                wings_command("Return")
            elif phase == 9:
                if not match(3) or values("Dark") != [1, 1]:
                    return False
                assert values("Areas") == [3, 1] and all(values("Boost")), views
                ue.log(f"GARDEN night wings 600 cm reentry, no extra loss {views}")
            elif phase == 10:
                if any(values("Boost")) or any(p[2] for p in poses):
                    return False
                assert match(3) and values("Areas") == [3, 1] and values("Dark") == [1, 1], views
                assert not any(values("Cast")) and all(0 < v["Steps"] <= 21 for v in views), views
                ue.log(f"GARDEN night wings boost expired first, nightfall ongoing {views} {poses}")
            elif phase == 11:
                if not match(7) or any(values("Areas") + values("Dark") + values("Steps")):
                    return False
                assert 0 < views[0]["SpeedCD"] <= 321 and 0 < views[0]["MistCD"] <= 481, views
                ue.log(f"GARDEN night wings nightfall expired, contact returned {views} {poses}")
                wings_command("Destroy")
            elif phase == 12:
                assert counts[0] <= 4 and counts[1] <= 3, counts
                if counts != [4, 3] or values("Lamps") != [4, 3] or any(values("Seen")) or any(p[0] for p in poses):
                    return False
                for group, expected in zip(wrecks, ((2, 2), (2, 1))):
                    assert tuple(sum(a.actor_has_tag(tag) for a in group) for tag in ("NGT_U10", "NGT_U11")) == expected, group
                wings_command("Verify")
                ue.log(f"GARDEN night wings four unique lamps, only witnessed wrecks {views} {counts}")
            else:
                if any(counts):
                    return False
                assert values("Lamps") == [4, 3] and not any(values("Seen")) and not any(p[0] for p in poses), views
                ue.log("GARDEN PIE passed, night wings fire, boost, nightfall visibility, private cooldowns, witnessed losses and cleanup")
                return True
    elif ancient_tomb_test:
        center = ue.Vector(-100, -11400, 0)
        ground = center + ue.Vector(0, 750, 0)
        air_exit = ground + ue.Vector(0, 0, 1200)
        pcs = (guest, host)
        now = ue.GameplayStatics.get_time_seconds(guest.get_world())

        def tomb_command(action, pc=host):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.AncientTombProbe " + action, pc)
            result = ue.SystemLibrary.get_console_variable_int_value("Realm.AncientTombResult")
            assert result == 1, (phase, action, pc, result)

        def tomb_view(pc):
            tomb_command("Read", pc)
            return tuple(ue.SystemLibrary.get_console_variable_int_value("Realm.AncientTomb" + key)
                         for key in ("HP", "Job", "Steps", "Paused", "Mage", "Dragon", "Release", "Air"))

        def part(site, key):
            mesh, = [m for m in site.get_components_by_class(ue.StaticMeshComponent)
                     if m.component_has_tag("AncientTomb" + key)]
            return mesh

        def location(site, key):
            return part(site, key).get_editor_property("relative_location")

        def scale(site, key):
            return part(site, key).get_editor_property("relative_scale3d").z

        def tomb(pc):
            sites = [b for b in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmBuilding)
                     if b.actor_has_tag("NGT_B11_Mesh") and not b.get_editor_property("hidden")
                     and (b.get_actor_location() - center).length() < 1]
            assert len(sites) <= 1
            return sites[0] if sites else None

        def visible_units(pc, key, point):
            return sum(1 for u in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)
                       if u.actor_has_tag(key + "_Mesh") and not u.get_editor_property("hidden")
                       and (u.get_actor_location() - point).length() < 1)

        def lamp(site):
            size = part(site, "Light").get_editor_property("relative_scale3d")
            assert abs(size.x - size.y) < .01
            return size.x

        def opening(site, key, start, end):
            left, right = [location(site, key + n).x for n in "LR"]
            assert abs(left + right) < 1 and start - .1 <= right <= end + .1, (key, left, right)
            return right - start

        def lanes(pc, ground_done, air_done):
            return (visible_units(pc, "NGT_U13" if ground_done else "NGT_U01", ground) == 1
                    and visible_units(pc, "NGT_U15" if air_done else "NGT_U10", air_exit) == 1
                    and visible_units(pc, "NGT_U01" if ground_done else "NGT_U13", ground) == 0
                    and visible_units(pc, "NGT_U10" if air_done else "NGT_U15", air_exit) == 0)

        if phase == 5:
            tomb_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            original = {"tiers": set(), "hit": set(), "mage": 0, "dragon": 0, "jobs": set()}
            start_age = now
        else:
            age = now - start_age
            own, remote = [tomb_view(pc) for pc in pcs]
            sites = [tomb(pc) for pc in pcs]
            assert age < 10 and remote[1:4] == (0, -1, 0), (phase, own, remote, original)
            if phase < 24:
                if not all(sites) or not own[0] or not remote[0]:
                    assert phase == 6, (phase, sites, own, remote)
                    return False
                if phase < 23:
                    assert own[0] == remote[0] == 2300, (phase, own, remote)
                work, public = [lamp(site) for site in sites]
                if phase > 6:
                    assert .93 < public < 1.07, ("enemy training light", phase, public)
                    doors = [(opening(s, "Gate", 96, 292), opening(s, "Dome", 104, 329)) for s in sites]
                    for state, (gate, dome) in zip((own, remote), doors):
                        assert gate < .1 or (state[4] and not state[5]), ("wrong gate", phase, state, gate)
                        assert dome < .1 or state[5], ("premature dome", phase, state, dome)
                        if phase not in (15, 16, 21, 22):
                            assert max(gate, dome) < .1 and state[4:] == (original["mage"], original["dragon"], 0, 0), (phase, state)
            if phase == 6:
                tiers = [scale(sites[0], n) for n in ("Lower", "Middle", "Upper", "Rim")]
                for i, z in enumerate(tiers):
                    if .10 < z < .90:
                        assert all(h > .99 for h in tiers[:i]), tiers
                        original["tiers"].add(i)
                if age < 2.6:
                    return False
                assert len(original["tiers"]) == 4 and min(tiers) > .99, original
                for site in sites:
                    assert all(part(site, n).is_visible() for n in ("GateL", "GateR", "DomeL", "DomeR", "Light"))
                    assert (part(site, "Base").get_socket_location("Exit") - ground).length() < 1
                    assert (part(site, "Base").get_socket_location("AirExit") - air_exit).length() < 1
                assert own == remote == (2300, 0, -1, 0, 0, 0, 0, 0) and all(lanes(pc, False, False) for pc in pcs)
                select(center)
                assert guest.order_production("NGT_U13")
                start_age = now
            elif phase == 12 and original.get("cancel"):
                if own[1] or work > 1.07:
                    assert age < 1.5, (own, work)
                    return False
                if age < 1:
                    return False
                assert own[1:4] == (0, -1, 0) and .93 < work < 1.07
                ue.log("GARDEN tomb cancelled, idle light, neither exit opened")
                assert guest.order_production("NGT_U13")
                original["cancel"] = False
                start_age = now
                return False
            elif phase in (7, 12, 18):
                if not own[1]:
                    return False
                assert own[1] not in original["jobs"] and 0 <= own[2] < 60 and not own[3], own
                original["jobs"].add(own[1])
                original["job"] = own[1]
                original["peak"] = 0
                tomb_command("Advance")
                start_age = now
            elif phase == 8:
                if own[2] < 585 or work < 1.1:
                    return False
                assert own[2] < 635 and own[1] == original["job"]
                ue.log(f"GARDEN tomb training light owner {work:.3f}, host {public:.3f}, paid steps {own[2]}")
                tomb_command("Pause")
            elif phase == 9:
                if not own[3]:
                    return False
                assert own[1] == original["job"]
                if original.get("pause") != (own, work):
                    original["pause"] = (own, work)
                    return False
                start_age = now
            elif phase == 10:
                assert original["pause"] == (own, work), ("unfrozen training", own, work)
                if age < .7:
                    return False
                ue.log(f"GARDEN tomb paused {age:.2f}s at {own[2]} steps and light {work:.3f}")
                tomb_command("Resume")
                start_age = now
            elif phase == 11:
                if own[2] < original["pause"][0][2] + 3:
                    return False
                assert own[1] == original["job"] and not own[3] and own[2] < 640
                assert guest.cancel_production()
                start_age = now
                original["cancel"] = True
            elif phase in (13, 19):
                limit = 640 if phase == 13 else 1700
                assert own[1] == original["job"] and not own[3], own
                original["peak"] = max(original["peak"], work)
                if own[2] < limit:
                    return False
                assert 2.6 < age < 4.5 and original["peak"] > 1.1, (age, own, original)
                ue.log(f"GARDEN tomb fully paid {limit} steps, live tail {age:.2f}s, private peak {original['peak']:.3f}")
                start_age = now
            elif phase in (14, 20):
                flying = phase == 20
                assert own[1:4] == (original["job"], 1700 if flying else 640, 0), own
                if age < 1.3:
                    return False
                assert all(lanes(pc, flying, False) for pc in pcs)
                ue.log(f"GARDEN tomb still blocked {age:.2f}s, mage/dragon/release/air {own[4:]}, doors {doors}")
                tomb_command("Sky" if flying else "Ground")
                start_age = now
            elif phase in (15, 21):
                flying = phase == 21
                idx = int(flying)
                assert age < 1.5, (phase, own, remote, doors)
                if any(door[idx] < (224.9 if flying else 195.9) for door in doors):
                    return False
                assert own[1:4] == (0, -1, 0) and own[4:6] == remote[4:6] and own[4 + idx] > 0
                assert all(state[6] > 0 and state[7] == idx for state in (own, remote)), (own, remote)
                assert all(lanes(pc, True, flying) for pc in pcs)
                if flying:
                    assert own[4] == original["mage"] and own[4] != own[5]
                original["mage"], original["dragon"] = own[4:6]
                ue.log(f"GARDEN tomb witnessed release guest {own[4:]} host {remote[4:]} gate/dome travel {doors}")
            elif phase in (16, 22):
                assert age < 2.5 and own[4:6] == remote[4:6] == (original["mage"], original["dragon"])
                if own[6] or remote[6] or any(max(door) > .1 for door in doors):
                    return False
                assert all(lanes(pc, True, phase == 22) for pc in pcs)
                ue.log(f"GARDEN tomb both exits shut after {age:.2f}s")
                if phase == 22:
                    tomb_command("Hit")
                    start_age = now
            elif phase == 17:
                assert guest.order_production("NGT_U15")
                start_age = now
            elif phase == 23:
                for i, site in enumerate(sites):
                    if abs(part(site, "Lower").get_editor_property("relative_rotation").roll) > .5:
                        original["hit"].add(i)
                if age < .95:
                    return False
                assert own[0] == remote[0] == 1900 and len(original["hit"]) == 2
                assert all(abs(part(s, "Lower").get_editor_property("relative_rotation").roll) < .1 for s in sites)
                ue.log("GARDEN tomb both bases shook and settled at 1900 HP")
                tomb_command("Destroy")
                start_age = now
            else:
                shells = [ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "AncientTombRemnant") for pc in pcs]
                assert age < 4 and all(len(group) <= 1 for group in shells), (phase, shells)
                if phase == 24:
                    for i, group in enumerate(shells):
                        if not group:
                            continue
                        wreck, = group
                        assert (wreck.get_actor_location() - center).length() < 1 and not part(wreck, "Light").is_visible()
                        left, right = [part(wreck, n).get_editor_property("relative_rotation").pitch for n in ("DomeL", "DomeR")]
                        x_left, x_right = [location(wreck, n).x for n in ("DomeL", "DomeR")]
                        assert abs(left + right) < .1 and abs(x_left + x_right) < .1, (i, left, right, x_left, x_right)
                        # The pitch crosses 35 degrees before the panels reach 230 cm. Check both in one sample.
                        if min(abs(left), abs(right)) > 35 and x_left < -230 and x_right > 230:
                            assert left * right < 0
                            if i not in original.setdefault("split", set()):
                                ue.log(f"GARDEN tomb wreck seat {i} split {left:.1f}/{right:.1f} at {x_left:.1f}/{x_right:.1f} cm")
                                original["split"].add(i)
                    if not all(shells) or any(scale(g[0], "Lower") > .3 for g in shells):
                        return False
                    assert len(original["split"]) == 2
                    ue.log("GARDEN tomb both lights off, domes split and tiers sank")
                else:
                    if any(sites) or any(shells):
                        return False
                    assert own == remote == (0, 0, -1, 0, original["mage"], original["dragon"], 0, 0)
                    assert all(lanes(pc, True, True) for pc in pcs)
                    ue.log("GARDEN PIE passed, ancient tomb private training, pause, cancellation, blocked ground and air, witnessed releases and cleanup")
                    return True
    elif night_wing_nest_test:
        center = ue.Vector(-100, -11400, 0)
        ground = center + ue.Vector(0, 750, 0)
        air_exit = ground + ue.Vector(0, 0, 1200)
        observer = center + ue.Vector(610, 375, 0)
        pcs = (guest, host)
        now = ue.GameplayStatics.get_time_seconds(guest.get_world())

        def wing_nest_command(action, pc=host):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.NightWingNestProbe " + action, pc)
            result = ue.SystemLibrary.get_console_variable_int_value("Realm.NightWingNestResult")
            assert result == 1, (phase, action, pc, result)

        def wing_nest_view(pc):
            wing_nest_command("Read", pc)
            return tuple(ue.SystemLibrary.get_console_variable_int_value("Realm.NightWingNest" + key)
                         for key in ("HP", "Job", "Steps", "Paused", "Gargoyle", "Release"))

        def part(site, key):
            mesh, = [m for m in site.get_components_by_class(ue.StaticMeshComponent)
                     if m.component_has_tag("NightWingNest" + key)]
            return mesh

        def location(site, key):
            return part(site, key).get_editor_property("relative_location")

        def scale(site, key):
            return part(site, key).get_editor_property("relative_scale3d").z

        def roll(site, key):
            return part(site, key).get_editor_property("relative_rotation").roll

        def wing_nest(pc):
            sites = [b for b in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmBuilding)
                     if b.actor_has_tag("NGT_B08_Mesh") and not b.get_editor_property("hidden")
                     and (b.get_actor_location() - center).length() < 1]
            assert len(sites) <= 1
            return sites[0] if sites else None

        def visible_units(pc, key, point):
            return sum(1 for u in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)
                       if u.actor_has_tag(key + "_Mesh") and not u.get_editor_property("hidden")
                       and (u.get_actor_location() - point).length() < 1)

        def mirror(site, key):
            left, right = [roll(site, key + side) for side in "LR"]
            assert abs(left + right) < .1, (phase, key, left, right)
            return right

        def opening(site):
            roof, claws = mirror(site, "Roof"), -mirror(site, "Claw")
            assert -.1 <= roof <= 78.1 and -.1 <= claws <= 52.1, (roof, claws)
            assert claws < .1 or roof > 77.9, ("claws before roof", phase, roof, claws)
            return roof, claws

        def blocked(pc):
            return (visible_units(pc, "NGT_U01", ground) == visible_units(pc, "NGT_U11", air_exit) == 1
                    and visible_units(pc, "FED_U09", observer + ue.Vector(0, 0, 1200)) == 1
                    and not visible_units(pc, "NGT_U10", air_exit))

        if phase == 5:
            wing_nest_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            original = {"rise": False, "hit": set(), "peak": 0, "opening": set(), "closing": set()}
            start_age = now
        else:
            age = now - start_age
            own, remote = [wing_nest_view(pc) for pc in pcs]
            sites = [wing_nest(pc) for pc in pcs]
            assert age < 33, (phase, own, remote, original)
            assert remote[1:4] == (0, -1, 0), ("enemy queue", phase, remote)
            if phase < 19:
                if not all(sites) or not own[0] or not remote[0]:
                    assert phase == 6, (phase, sites, own, remote)
                    return False
                work, public = [mirror(site, "Eave") for site in sites]
                assert abs(public) < 7.1 and abs(work) < 17.1, ("wing amplitude", phase, work, public)
                doors = [opening(site) for site in sites]
                if phase < 18:
                    assert own[0] == remote[0] == 1700, (own, remote)
                for state, door in zip((own, remote), doors):
                    assert state[4] or max(door) < .1, ("opened without gargoyle", phase, state, door)
                    if phase <= 15:
                        assert state[4:] == (0, 0), ("premature release", phase, state)
            if phase == 6:
                left, right = [scale(sites[0], "Frame" + side) for side in "LR"]
                original["rise"] |= left > right + .04
                if age < 2:
                    return False
                assert original["rise"] and min(left, right) > .99 and own[1:4] == (0, -1, 0)
                for site in sites:
                    assert (part(site, "Base").get_socket_location("AirExit") - air_exit).length() < 1
                    for side in "LR":
                        assert all(part(site, n + side).is_visible() for n in ("Eave", "Roof", "Claw"))
                        assert abs(abs(location(site, "Slab" + side).y) - 270) < 1
                assert all(blocked(pc) for pc in pcs)
                select(center)
                assert guest.order_production("NGT_U10")
                start_age = now
            elif phase == 7:
                if own[2] < 130 or abs(work) < 8:
                    return False
                assert own[2] < 175 and not own[3], (own, work)
                original["first"] = own[1]
                ue.log(f"GARDEN nest private eaves own {own} {work:.2f} host {remote} {public:.2f}")
                wing_nest_command("Pause")
            elif phase == 8:
                if not own[3]:
                    return False
                assert own[1] == original["first"]
                if original.get("pause") != (own, work):
                    original["pause"] = (own, work)
                    return False
                start_age = now
            elif phase == 9:
                assert original["pause"] == (own, work), ("paused movement", original["pause"], own, work)
                if age < .75:
                    return False
                ue.log(f"GARDEN nest frozen for {age:.2f}s {own} {work:.2f}")
                wing_nest_command("Resume")
            elif phase == 10:
                if own[2] < original["pause"][0][2] + 16:
                    return False
                assert own[1] == original["first"] and not own[3] and work != original["pause"][1]
                assert guest.cancel_production()
                start_age = now
            elif phase == 11:
                assert age < 2, (own, work)
                if own[1] or abs(work) > 7.1:
                    return False
                start_age = now
            elif phase == 12:
                assert own[1:4] == (0, -1, 0) and abs(work) < 7.1
                if age < 1.25:
                    return False
                ue.log("GARDEN nest cancelled, idle eaves, neither peer saw a release")
                assert guest.order_production("NGT_U10")
                start_age = now
            elif phase == 13:
                if not own[1]:
                    return False
                assert own[1] != original["first"] and own[2] < 30 and not own[3], own
                original["second"] = own[1]
            elif phase == 14:
                assert own[1] == original["second"] and not own[3], own
                original["peak"] = max(original["peak"], abs(work))
                if own[2] < 480:
                    return False
                assert original["peak"] > 15 and 23 < age < 31, (age, original)
                ue.log(f"GARDEN nest fully paid after {age:.2f}s, peak roll {original['peak']:.2f}, blocked {own}")
                start_age = now
            elif phase == 15:
                assert own[1:4] == (original["second"], 480, 0), own
                if age < 1.35:
                    return False
                assert all(blocked(pc) for pc in pcs)
                ue.log(f"GARDEN nest still blocked after {age:.2f}s, closed roofs and claws {doors}")
                wing_nest_command("Clear")
                start_age = now
            elif phase == 16:
                assert age < 1.5, ("no joint release", own, remote, doors)
                for i, (roof, claws) in enumerate(doors):
                    if roof > .1 and claws < .1:
                        original["opening"].add(i)
                if any(claws < 51.9 for roof, claws in doors):
                    return False
                assert len(original["opening"]) == 2
                assert own[1:4] == (0, -1, 0) and own[4] == remote[4] > 0 and min(own[5], remote[5]) > 0
                for pc in pcs:
                    assert visible_units(pc, "NGT_U10", air_exit) == visible_units(pc, "NGT_U01", ground) == 1
                    assert visible_units(pc, "FED_U01", observer) == 1 and not visible_units(pc, "NGT_U11", air_exit)
                original["gargoyle"] = own[4]
                ue.log(f"GARDEN nest both saw gargoyle {own[4]} over ground worker at (0,750,1200), open {doors}")
            elif phase == 17:
                assert own[4] == remote[4] == original["gargoyle"] and age < 2.5
                for i, (roof, claws) in enumerate(doors):
                    if roof > .1 and claws < .1:
                        original["closing"].add(i)
                if own[5] or remote[5] or any(roof > .1 for roof, claws in doors):
                    return False
                assert len(original["closing"]) == 2
                ue.log(f"GARDEN nest both closed claws before roofs, settled {age:.2f}s after clear")
                wing_nest_command("Hit")
                start_age = now
            elif phase == 18:
                assert own[4] == remote[4] == original["gargoyle"] and all(max(d) < .1 for d in doors)
                for i, site in enumerate(sites):
                    if abs(mirror(site, "Frame")) > 2:
                        original["hit"].add(i)
                if age < 1:
                    return False
                assert len(original["hit"]) == 2 and own[0] == remote[0] == 1300
                assert all(abs(mirror(site, "Frame")) < .1 for site in sites)
                ue.log("GARDEN nest frames shook and settled at 1300 HP on both peers")
                wing_nest_command("Destroy")
                start_age = now
            else:
                shells = [ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "NightWingNestRemnant") for pc in pcs]
                assert age < 4 and all(len(group) <= 1 for group in shells), (phase, shells)
                if phase == 19:
                    if not all(shells):
                        return False
                    for wreck, in shells:
                        assert (wreck.get_actor_location() - center).length() < 1 and max(opening(wreck)) < .1
                        if scale(wreck, "FrameL") > .231:
                            return False
                        assert abs(mirror(wreck, "Eave") - 96) < .1
                        for side, sign in zip("LR", (-1, 1)):
                            assert abs(scale(wreck, "Frame" + side) - .23) < .002
                            assert abs(location(wreck, "Slab" + side).y - sign * 90) < 1
                            eave = location(wreck, "Eave" + side)
                            assert abs(eave.y - sign * 503) < 1 and abs(eave.z - 56) < 1
                    ue.log("GARDEN nest both wrecks sealed the pit and dropped the wings")
                else:
                    if any(sites) or any(shells):
                        return False
                    assert not own[0] and not remote[0] and own[4] == remote[4] == original["gargoyle"]
                    assert all(visible_units(pc, "NGT_U10", air_exit) == 1 for pc in pcs)
                    ue.log("GARDEN PIE passed, night wing nest private progress, pause, cancellation, blocked air exit, witnessed release and cleanup")
                    return True
    elif black_iron_foundry_test:
        center = ue.Vector(-100, -11400, 0)
        exit_point = center + ue.Vector(0, 650, 0)
        pcs = (guest, host)
        now = ue.GameplayStatics.get_time_seconds(guest.get_world())

        def foundry_command(action, pc=host):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.BlackIronFoundryProbe " + action, pc)
            result = ue.SystemLibrary.get_console_variable_int_value("Realm.BlackIronFoundryResult")
            assert result == 1, (phase, action, pc, result)

        def foundry_view(pc):
            foundry_command("Read", pc)
            return tuple(ue.SystemLibrary.get_console_variable_int_value("Realm.BlackIronFoundry" + key)
                         for key in ("HP", "Job", "Steps", "Paused", "Rider"))

        def part(site, key):
            mesh, = [m for m in site.get_components_by_class(ue.StaticMeshComponent)
                     if m.component_has_tag("BlackIronFoundry" + key)]
            return mesh

        def location(site, key):
            return part(site, key).get_editor_property("relative_location")

        def scale(site, key):
            return part(site, key).get_editor_property("relative_scale3d").z

        def roll(site, key):
            return part(site, key).get_editor_property("relative_rotation").roll

        def foundry(pc):
            sites = [b for b in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmBuilding)
                     if b.actor_has_tag("NGT_B07_Mesh") and not b.get_editor_property("hidden")
                     and (b.get_actor_location() - center).length() < 1]
            assert len(sites) <= 1
            return sites[0] if sites else None

        def visible_units(pc, key):
            return sum(1 for u in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)
                       if u.actor_has_tag(key + "_Mesh") and not u.get_editor_property("hidden")
                       and (u.get_actor_location() - exit_point).length() < 1)

        def casting(site):
            mold = location(site, "Mold").z
            chain = scale(site, "Chain")
            stream, pool = [part(site, n).is_visible() for n in ("Stream", "Pool")]
            assert abs(chain - (316 - mold) / 192) < .005, (mold, chain)
            assert not pool or abs(location(site, "Pool").z - mold) < 1
            assert not stream or abs(mold - 236) < 1
            assert not any(part(site, key).is_visible() for key in ("SpillL", "SpillR"))
            return mold, chain, stream, pool, scale(site, "Bellows"), roll(site, "Wheel")

        def gate(site):
            left, right = [location(site, n).x for n in ("GateL", "GateR")]
            assert abs(left + right) < 1 and 111 < right < 344, (left, right)
            return right

        if phase == 5:
            foundry_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            original = {"rise": False, "hit": set(), "pour": False, "lower": False}
            start_age = now
        else:
            age = now - start_age
            own, remote = [foundry_view(pc) for pc in pcs]
            sites = [foundry(pc) for pc in pcs]
            assert age < 23, (phase, own, remote, original)
            assert remote[1:4] == (0, -1, 0), ("enemy queue", phase, remote)
            if phase < 19:
                if not all(sites) or not own[0] or not remote[0]:
                    assert phase == 6, (phase, sites, own, remote)
                    return False
                work, public = [casting(site) for site in sites]
                gates = [gate(site) for site in sites]
                assert abs(public[0] - 124) < 1 and not any(public[2:4]), ("enemy casting", phase, public)
                if phase < 18:
                    assert own[0] == remote[0] == 2100, (own, remote)
                if phase <= 15:
                    assert not own[4] and not remote[4] and max(gates) < 113, ("premature release", phase, own, remote, gates)
                for state, door in zip((own, remote), gates):
                    assert door < 113 or state[4], ("opened without a rider", phase, state, door)
            if phase == 6:
                heights = [scale(sites[0], n) for n in ("StackL", "StackR")]
                original["rise"] |= abs(heights[0] - heights[1]) > .04
                if age < 2:
                    return False
                assert original["rise"] and min(heights) > .99 and own[1:4] == (0, -1, 0)
                assert all((part(site, "Base").get_socket_location("Exit") - exit_point).length() < 1 for site in sites)
                assert all(visible_units(pc, "NGT_U01") == 1 for pc in pcs)
                select(center)
                assert guest.order_production("NGT_U07")
                start_age = now
            elif phase == 7:
                if own[2] < 126:
                    return False
                assert own[2] < 155 and all(work[2:4]) and not own[3], (own, work)
                original["first"] = own[1]
                ue.log(f"GARDEN foundry pour own {own} {work} host {remote} {public}")
                foundry_command("Pause")
            elif phase == 8:
                if not own[3]:
                    return False
                assert own[1] == original["first"] and all(work[2:4])
                original["pause"] = (own, work)
                start_age = now
            elif phase == 9:
                assert original["pause"] == (own, work), ("paused movement", original["pause"], own, work)
                if age < .75:
                    return False
                ue.log(f"GARDEN foundry frozen for {age:.2f}s {own} {work}")
                foundry_command("Resume")
            elif phase == 10:
                if own[2] < original["pause"][0][2] + 16:
                    return False
                assert own[1] == original["first"] and not own[3] and work[3] and work[4:] != original["pause"][1][4:]
                assert guest.cancel_production()
                start_age = now
            elif phase == 11:
                assert age < 2, (own, work)
                if own[1] or abs(work[0] - 124) > 1 or any(work[2:4]):
                    return False
                start_age = now
            elif phase == 12:
                assert own[1:4] == (0, -1, 0) and abs(work[0] - 124) < 1 and not any(work[2:4])
                if age < 1.25:
                    return False
                ue.log("GARDEN foundry cancelled, mold down, neither peer saw a release")
                assert guest.order_production("NGT_U07")
                start_age = now
            elif phase == 13:
                if not own[1]:
                    return False
                assert own[1] != original["first"] and own[2] < 30 and not own[3], own
                original["second"] = own[1]
            elif phase == 14:
                assert own[1] == original["second"] and not own[3], own
                original["pour"] |= all(work[2:4])
                original["lower"] |= own[2] > 200 and 130 < work[0] < 230 and not work[2]
                if own[2] < 280:
                    return False
                assert original["pour"] and original["lower"] and 13 < age < 18, (age, original)
                ue.log(f"GARDEN foundry fully paid after {age:.2f}s, blocked {own}")
                start_age = now
            elif phase == 15:
                assert own[1:4] == (original["second"], 280, 0) and abs(work[0] - 124) < 1 and not any(work[2:4])
                if age < 1.35:
                    return False
                assert all(visible_units(pc, "NGT_U01") == 1 and not visible_units(pc, "NGT_U07") for pc in pcs)
                ue.log(f"GARDEN foundry still blocked after {age:.2f}s, closed gates {gates}")
                foundry_command("Clear")
                start_age = now
            elif phase == 16:
                assert age < 1.5, ("no joint release", own, remote, gates)
                if min(gates) < 342:
                    return False
                assert own[1:4] == (0, -1, 0) and own[4] == remote[4] > 0
                assert all(visible_units(pc, "NGT_U07") == 1 for pc in pcs)
                original["rider"] = own[4]
                ue.log(f"GARDEN foundry both saw rider {own[4]} at 650 cm, gates {gates}, {age:.2f}s after clear")
            elif phase == 17:
                assert own[4] == remote[4] == original["rider"] and age < 2.5
                if max(gates) > 112.1:
                    return False
                assert all(visible_units(pc, "NGT_U07") == 1 for pc in pcs)
                ue.log(f"GARDEN foundry doors closed {age:.2f}s after clear")
                foundry_command("Hit")
                start_age = now
            elif phase == 18:
                assert max(gates) < 113 and own[4] == remote[4] == original["rider"]
                for i, site in enumerate(sites):
                    angles = [roll(site, key) for key in ("StackL", "StackR")]
                    if min(map(abs, angles)) > .5:
                        original["hit"].add(i)
                if age < 1 or len(original["hit"]) < 2:
                    return False
                assert own[0] == remote[0] == 1700
                assert all(abs(roll(site, n)) < .1 for site in sites for n in ("StackL", "StackR"))
                ue.log("GARDEN foundry stacks shook and settled at 1700 HP on both peers")
                foundry_command("Destroy")
                start_age = now
            else:
                shells = [ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "BlackIronFoundryRemnant") for pc in pcs]
                assert age < 4 and all(len(group) <= 1 for group in shells), (phase, shells)
                if phase == 19:
                    if not all(shells):
                        return False
                    fallen = []
                    for wreck, in shells:
                        assert (wreck.get_actor_location() - center).length() < 1
                        assert not any(part(wreck, n).is_visible() for n in ("Stream", "Pool"))
                        left, right = [roll(wreck, n) for n in ("StackL", "StackR")]
                        if left < 40 or right > -40:
                            return False
                        assert all(part(wreck, n).is_visible() for n in ("SpillL", "SpillR"))
                        fallen.append((left, right))
                    ue.log(f"GARDEN foundry both wrecks spilled and folded {fallen}")
                else:
                    if any(sites) or any(shells):
                        return False
                    assert not own[0] and not remote[0] and own[4] == remote[4] == original["rider"]
                    ue.log("GARDEN PIE passed, black iron foundry private casting, pause, cancellation, blocked exit, witnessed release and cleanup")
                    return True
    elif memory_gallery_test:
        center = ue.Vector(0, -11500, 0)
        pcs = (guest, host)
        now = ue.GameplayStatics.get_time_seconds(guest.get_world())

        def gallery_command(action, pc=host):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.MemoryGalleryProbe " + action, pc)
            result = ue.SystemLibrary.get_console_variable_int_value("Realm.MemoryGalleryResult")
            assert result == 1, (phase, action, pc, result)

        def gallery_view(pc):
            gallery_command("Read", pc)
            return tuple(ue.SystemLibrary.get_console_variable_int_value("Realm.MemoryGallery" + key)
                         for key in ("HP", "Job", "Steps", "Paused"))

        def gallery(pc):
            sites = [b for b in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmBuilding)
                     if b.actor_has_tag("NGT_B06_Mesh") and not b.get_editor_property("hidden")
                     and (b.get_actor_location() - center).length() < 1]
            assert len(sites) <= 1
            return sites[0] if sites else None

        def gallery_part(site, name):
            part, = [m for m in site.get_components_by_class(ue.StaticMeshComponent)
                     if m.component_has_tag("MemoryGallery" + name)]
            return part

        def manuscript(site):
            scroll, roller, seal = [gallery_part(site, n) for n in ("Scroll", "Roller", "Seal")]
            width = scroll.get_editor_property("relative_scale3d").y
            edge = roller.get_editor_property("relative_location").y
            assert scroll.is_visible() == roller.is_visible(), (phase, width, edge)
            if scroll.is_visible():
                assert 0 < width < 1.001 and abs(edge - (616 * width - 308)) < .5, (phase, width, edge)
            return scroll.is_visible(), seal.is_visible(), width, seal.get_editor_property("relative_location").z

        def arch_angles(site):
            return [gallery_part(site, f"Arch{i}").get_editor_property("relative_rotation").roll for i in range(1, 6)]

        if phase == 5:
            gallery_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = now
            original = {"lamps": [set(), set()], "rising": False, "hit": set(), "out": [set(), set()]}
        else:
            sites = [gallery(pc) for pc in pcs]
            own, remote = [gallery_view(pc) for pc in pcs]
            age = now - start_age
            studies = guest.observed_studies()
            assert age < 32, (phase, own, remote, original)
            assert host.observed_studies() == 0 and remote[1:] == (0, -1, 0), (phase, remote)
            if sites[1]:
                assert manuscript(sites[1])[:2] == (False, False), ("enemy saw research", phase, remote)
            if phase < 18:
                if not all(sites) or not own[0] or not remote[0]:
                    assert phase == 6, (phase, sites, own, remote)
                    return False
                shown, sealed, width, height = manuscript(sites[0])
                if phase < 14:
                    assert studies == 0 and not sealed, (phase, own, studies, height)
                if phase < 17:
                    assert own[0] == remote[0] == 1350, (phase, own, remote)
                if own[1] and shown:
                    assert abs(width - max(.01, own[2] / 400)) <= .016, (phase, width, own)
            if phase == 6:
                assert not shown and own[1:] == (0, -1, 0)
                for i, site in enumerate(sites):
                    arches = [gallery_part(site, f"Arch{k}").get_editor_property("relative_scale3d").z for k in range(1, 6)]
                    assert all(a + .01 >= b for a, b in zip(arches, arches[1:])), arches
                    original["rising"] |= not i and arches[0] > arches[-1] + .15
                    lamps = [gallery_part(site, f"Light{k}") for k in range(1, 6)]
                    if arches[-1] > .99 and all(lamp.is_visible() for lamp in lamps):
                        values = [lamp.get_editor_property("relative_scale3d").z for lamp in lamps]
                        assert min(values) >= .34 and max(values) <= 1.21, values
                        original["lamps"][i].add(values.index(max(values)))
                if not all(len(indices) == 5 for indices in original["lamps"]):
                    return False
                assert original["rising"], original
                ue.log("GARDEN gallery five arches raised and five lamps cycled on both peers")
                select(center)
                assert guest.order_production("NGT_T01")
                start_age = now
            elif phase == 7:
                if own[2] < 60 or not shown:
                    return False
                assert own[2] < 120 and not own[3]
                original["first"] = own[1]
                gallery_command("Pause")
            elif phase == 8:
                if not own[3] or abs(width - own[2] / 400) > .001:
                    return False
                assert shown and own[1] == original["first"]
                original["pause"] = (own, width)
                start_age = now
            elif phase == 9:
                assert shown and (own, width) == original["pause"], (own, width, original)
                if age < .75:
                    return False
                ue.log(f"GARDEN gallery frozen guest {own} at {width:.3f}, host {remote}")
                gallery_command("Resume")
            elif phase == 10:
                if own[2] < original["pause"][0][2] + 20:
                    return False
                assert shown and not own[3] and own[1] == original["first"]
                assert guest.cancel_production()
                start_age = now
            elif phase == 11:
                assert age < 2, ("late cancellation", own, shown)
                if own[1] or shown:
                    return False
                start_age = now
            elif phase == 12:
                assert not shown and own[1:] == (0, -1, 0)
                if age < 1.3:
                    return False
                ue.log("GARDEN gallery cancelled without seal or study")
                assert guest.order_production("NGT_T01")
                start_age = now
            elif phase == 13:
                if not own[1] or not shown:
                    return False
                assert own[1] != original["first"] and own[2] < 30 and not own[3], own
                original["second"] = own[1]
                original["progress"] = 0
                original["high"] = False
                ue.log(f"GARDEN gallery restarted {own}")
            elif phase == 14:
                if not studies:
                    assert not sealed and shown and own[1] == original["second"] and not own[3], own
                    assert own[2] >= original["progress"]
                    original["progress"] = own[2]
                    return False
                assert studies == 1 and own[1:] == (0, -1, 0) and original["progress"] >= 380
                if not sealed:
                    return False
                assert shown and width > .99
                original["high"] |= height > 185
                if height > 151:
                    return False
                assert original["high"] and abs(height - 149) < 2 and 19 < age < 24, (height, age)
                ue.log(f"GARDEN gallery study complete after {age:.2f}s, owner seal Z {height:.1f}, host {remote}")
                start_age = now
                original["shrinking"] = False
            elif phase == 15:
                assert studies == 1 and age < 1.6
                if shown:
                    original["shrinking"] |= not sealed and .05 < width < .95
                    return False
                assert not sealed and original["shrinking"]
                ue.log(f"GARDEN gallery scroll retracted {age:.2f}s after stamping")
            elif phase == 16:
                assert not shown and not sealed and studies == 1
                gallery_command("Hit")
                start_age = now
            elif phase == 17:
                assert not shown and not sealed and studies == 1
                for i, site in enumerate(sites):
                    angles = arch_angles(site)
                    if max(map(abs, angles)) > .5:
                        original["hit"].add(i)
                if age < 1 or len(original["hit"]) < 2:
                    return False
                assert own[0] == remote[0] == 950 and all(max(map(abs, arch_angles(site))) < .1 for site in sites)
                ue.log("GARDEN gallery both peers saw arches shake and settle at 950 HP")
                gallery_command("Destroy")
                start_age = now
            else:
                shells = [ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "MemoryGalleryRemnant") for pc in pcs]
                assert all(len(group) <= 1 for group in shells) and age < 4, (phase, shells)
                if phase == 18:
                    fallen = []
                    for i, group in enumerate(shells):
                        if not group:
                            continue
                        wreck, = group
                        assert (wreck.get_actor_location() - center).length() < 1
                        assert manuscript(wreck)[:2] == (False, False)
                        lit = [gallery_part(wreck, f"Light{k}").is_visible() for k in range(1, 6)]
                        assert lit == sorted(lit), lit
                        original["out"][i].add(sum(lit))
                        angles = arch_angles(wreck)
                        if not any(lit) and min(map(abs, angles)) > 30 and all(a * b < 0 for a, b in zip(angles, angles[1:])):
                            bays = [gallery_part(wreck, f"Arch{k}").get_editor_property("relative_location").y for k in range(1, 6)]
                            assert all(b - a > 150 for a, b in zip(bays, bays[1:])), bays
                            fallen.append(angles)
                    if len(fallen) < 2:
                        return False
                    assert all({0, 1, 2, 3, 4} <= counts for counts in original["out"]), original
                    ue.log(f"GARDEN gallery both lamp rows extinguished in sequence, arch rolls {fallen}")
                else:
                    if any(shells) or any(sites):
                        return False
                    assert own[0] == remote[0] == 0 and studies == 1
                    ue.log("GARDEN PIE passed, memory gallery private pause, cancel, restart, seal, hit and cleanup on both peers")
                    return True
    elif soul_palace_test:
        center = ue.Vector(-100, -11400, 0)
        pcs = (guest, host)
        now = ue.GameplayStatics.get_time_seconds(guest.get_world())

        def palace_command(action, pc=host):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.SoulPalaceProbe " + action, pc)
            result = ue.SystemLibrary.get_console_variable_int_value("Realm.SoulPalaceResult")
            assert result == 1, (phase, action, pc, result)

        def palace_view(pc):
            palace_command("Read", pc)
            return tuple(ue.SystemLibrary.get_console_variable_int_value("Realm.SoulPalace" + key)
                         for key in ("HP", "Cooldown", "Stored", "Queued", "Progress", "Pages", "Seals", "Soldier"))

        def palace(pc):
            sites = [b for b in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmBuilding)
                     if b.actor_has_tag("NGT_B12_Mesh") and not b.get_editor_property("hidden")
                     and (b.get_actor_location() - center).length() < 1]
            assert len(sites) <= 1
            return sites[0] if sites else None

        def part(site, name):
            mesh, = [m for m in site.get_components_by_class(ue.StaticMeshComponent)
                     if m.component_has_tag("SoulPalace" + name)]
            return mesh

        def scale(site, name):
            return part(site, name).get_editor_property("relative_scale3d").z

        def pitch(site, name):
            return part(site, name).get_editor_property("relative_rotation").pitch

        def panes(site):
            return tuple(part(site, "Pane" + suffix).is_visible() for suffix in "LMR")

        def seals(site):
            return [i for i in range(1, 6) if part(site, f"Seal{i}").is_visible()]

        def book(site):
            left, right = [pitch(site, n) for n in ("LeafL", "LeafR")]
            assert abs(left + right) < .1, (phase, left, right)
            return left

        def rejection(expected):
            message = guest.get_selection_message()
            assert age < 1.8, (phase, expected, message)
            return expected in message and age > .4

        if phase == 5:
            palace_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            original = {"hall": False, "frame": False, "open": set(), "seen": set(), "stamped": set(),
                        "raised": set(), "hit": set(), "shards": set(), "closed": set()}
            start_age = now
        else:
            age = now - start_age
            own, remote = [palace_view(pc) for pc in pcs]
            sites = [palace(pc) for pc in pcs]
            dark = (False, False, False)
            assert age < 8, (phase, own, remote, original, guest.get_selection_message())
            assert remote[1:5] == (0, 0, 0, -1) and not remote[6], ("enemy charge or queue", phase, remote)
            if phase < 18:
                if not all(sites) or not own[0] or not remote[0]:
                    assert phase == 6, (phase, own, remote)
                    return False
                if phase < 17:
                    assert own[0] == remote[0] == 2500, (own, remote)
                assert panes(sites[1]) == dark and not seals(sites[1]), ("enemy pane or seal", phase, remote)
                leaves = [book(s) for s in sites]
                if phase != 14:
                    assert not own[5] and not remote[5] and not seals(sites[0]) and max(map(abs, leaves)) < .1
                    if phase > 6:
                        assert all(scale(s, "Beacon") < 1.07 for s in sites)
                if phase < 14:
                    assert own[3:5] == (0, -1) and not own[7] and not remote[7]
            if phase == 6:
                hall, frame = [scale(sites[0], name) for name in ("Hall", "Frame")]
                original["hall"] |= .1 < hall < .9 and frame < .1
                original["frame"] |= hall > .99 and .1 < frame < .9
                if age < 2.4:
                    return False
                assert original["hall"] and original["frame"] and min(hall, frame) > .99
                assert 3400 < own[1] < 3600 and not own[2] and panes(sites[0]) == dark
                for site in sites:
                    assert all(part(site, n).is_visible() for n in ("LeafL", "LeafR", "Beacon"))
                    for socket, offset in (("Book", ue.Vector(-128, 0, 438)), ("Emitter", ue.Vector(269, 0, 855))):
                        assert (part(site, "Base").get_socket_location(socket) - center - offset).length() < 1
                select(center)
                palace_command("Cast", guest)
                start_age = now
            elif phase == 7:
                assert own[1] > 2400 and not own[2] and panes(sites[0]) == dark
                if not rejection("技能尚未充能"):
                    return False
                ue.log("GARDEN SoulPalace phase 7 charging rejected, both books closed")
                palace_command("First")
                start_age = now
            elif phase in (8, 9, 10):
                threshold = (2400, 1200, 0)[phase - 8]
                count = phase - 7
                visible = panes(sites[0])
                if own[1] > threshold:
                    assert visible == tuple(i < count - 1 for i in range(3)), (phase, own, visible)
                    return False
                if visible != tuple(i < count for i in range(3)):
                    assert age < 1.4, (phase, own, visible)
                    return False
                assert .7 < age < 1.5 and not own[2]
                ue.log(f"GARDEN SoulPalace phase {phase} owner cooldown {own[1]}, panes {visible}, host dark")
                if phase == 10:
                    palace_command("Cast", guest)
                else:
                    palace_command("Second" if phase == 8 else "Ready")
                start_age = now
            elif phase == 11:
                assert own[1:3] == (0, 0) and all(panes(sites[0]))
                if not rejection("没有可重塑的魂灯记录"):
                    return False
                ue.log("GARDEN SoulPalace phase 11 empty library rejected, charge intact")
                palace_command("Casualties")
                start_age = now
            elif phase == 12:
                if age < .6:
                    return False
                palace_command("Collect")
                start_age = now
            elif phase == 13:
                if own[2] != 6:
                    return False
                assert not own[1] and all(panes(sites[0])) and guest.get_selection_count() == 1
                ue.log("GARDEN SoulPalace phase 13 six infantry souls recovered, guest casting NGT_A17")
                palace_command("Cast", guest)
                start_age = now
            elif phase == 14:
                for i, (state, site, angle) in enumerate(zip((own, remote), sites, leaves)):
                    if state[5] and abs(angle - 26) < .1:
                        assert abs(scale(site, "Beacon") - 1.55) < .02
                        original["open"].add(i)
                marks = seals(sites[0])
                if own[5]:
                    assert own[1] > 3500 and own[2:4] == (1, 5) and own[6] == 5 and not own[7], own
                    if own[5] < 45:
                        assert panes(sites[0]) == dark
                    original["steps"] = max(original.get("steps", 0), own[4])
                if marks:
                    assert marks == list(range(1, len(marks) + 1)) and abs(leaves[0] - 26) < .1
                    original["seen"].add(len(marks))
                    for index in marks:
                        key = f"Seal{index}"
                        assert abs(pitch(sites[0], key) - (26 if index <= 3 else -26)) < .1
                        offset = part(sites[0], key).get_editor_property("relative_location") - ue.Vector(0, 128, 438)
                        assert abs(offset.x) < 1 and abs(offset.y) < 1 and -1 < offset.z < 46
                        if offset.z > 1:
                            assert index not in original["stamped"]
                            original["raised"].add(index)
                        else:
                            original["stamped"].add(index)
                if age < 2.45 or own[5] or remote[5] or marks or max(map(abs, leaves)) > .1:
                    return False
                assert original["open"] == {0, 1} and original["steps"] > 30, original
                assert original["seen"] == original["raised"] == original["stamped"] == set(range(1, 6)), original
                ue.log("GARDEN SoulPalace phase 14 five sequential owner stamps, both books and beacons pulsed, host saw no count")
                start_age = now
            elif phase == 15:
                if not own[7] or not remote[7]:
                    return False
                assert own[7] == remote[7] and own[2:4] == (1, 4) and panes(sites[0]) == dark
                original["first"] = own[7]
                ue.log(f"GARDEN SoulPalace phase 15 first reformed infantry {own[7]}, four queued, one stored")
                palace_command("Cast", guest)
                start_age = now
            elif phase == 16:
                assert own[2:4] == (1, 4) and own[7] == remote[7] == original["first"]
                if not rejection("技能尚未充能"):
                    return False
                ue.log("GARDEN SoulPalace phase 16 repeat rejected, no second cue")
                palace_command("Hit")
                start_age = now
            elif phase == 17:
                for i, site in enumerate(sites):
                    if abs(part(site, "Hall").get_editor_property("relative_rotation").roll) > .5:
                        original["hit"].add(i)
                if age < .9:
                    return False
                assert len(original["hit"]) == 2 and own[0] == remote[0] == 2100
                assert all(abs(part(s, "Hall").get_editor_property("relative_rotation").roll) < .1 for s in sites)
                ue.log("GARDEN SoulPalace phase 17 both halls shook and settled at 2100 HP")
                palace_command("Destroy")
                start_age = now
            else:
                shells = [ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "SoulPalaceRemnant") for pc in pcs]
                assert age < 4 and all(len(group) <= 1 for group in shells), (phase, shells)
                if phase == 18:
                    for i, group in enumerate(shells):
                        if not group:
                            continue
                        wreck, = group
                        assert (wreck.get_actor_location() - center).length() < 1
                        assert not part(wreck, "Beacon").is_visible() and not seals(wreck)
                        if all(panes(wreck)) and pitch(wreck, "PaneL") < -45 and pitch(wreck, "PaneR") > 45:
                            assert all(part(wreck, n).get_editor_property("relative_location").y > -260
                                       for n in ("PaneL", "PaneM", "PaneR"))
                            original["shards"].add(i)
                        if panes(wreck) == dark and abs(book(wreck) + 55) < .1:
                            original["closed"].add(i)
                    if len(original["closed"]) != 2:
                        return False
                    assert len(original["shards"]) == 2
                    ue.log("GARDEN SoulPalace phase 18 both books closed and windows shattered")
                else:
                    if any(sites) or any(shells):
                        return False
                    assert own[0] == remote[0] == 0 and guest.get_selection_count() == 0
                    assert own[2:4] == (1, 4) and own[7] == remote[7] == original["first"]
                    ue.log("GARDEN PIE passed, soul palace private charge and stamps, witnessed book, real reform, rejections and cleanup")
                    return True
    elif name_tower_test:
        pcs = (guest, host)
        now = ue.GameplayStatics.get_time_seconds(guest.get_world())

        def probe(action, pc=host):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.NameTowerProbe " + action, pc)
            value = ue.SystemLibrary.get_console_variable_int_value("Realm.NameTowerResult")
            assert value > 0, (phase, action, pc, value)
            return value

        def view(pc):
            probe("Read", pc)
            return tuple(ue.SystemLibrary.get_console_variable_int_value("Realm.NameTower" + key)
                         for key in ("HP", "Cooldown", "Stored", "Queued", "Steps", "Lamps", "Soldier"))

        def piece(actor, name):
            mesh, = [m for m in actor.get_components_by_class(ue.StaticMeshComponent) if m.component_has_tag("NameTower" + name)]
            return mesh

        def pose(actor):
            return (piece(actor, "Wick").get_editor_property("relative_scale3d").z, piece(actor, "Ink").is_visible(),
                    piece(actor, "ArmorL").get_editor_property("relative_location").x,
                    piece(actor, "ArmorR").get_editor_property("relative_location").x,
                    piece(actor, "Gate").get_editor_property("relative_scale3d").z,
                    piece(actor, "AirGate").get_editor_property("relative_location").z)

        def closed(state):
            return abs(state[2] + 125) < 1 and abs(state[3] - 125) < 1 and state[4] > .99

        def spire_angle(actor):
            rot = piece(actor, "Spire").get_editor_property("relative_rotation")
            return max(abs(rot.pitch), abs(rot.roll), abs(rot.yaw))

        if phase == 5:
            core = next((b for b in buildings if b.actor_has_tag("NGT_B01_Mesh")), None)
            if not core or len(units) != 3:
                return False
            home = core.get_actor_location()
            # Use the clear northern pad. The southern corner at this spawn is protected road.
            position = school_site("B03")
            click("NGT_B04")
            assert guest.confirm_building(screen(position))
            start_age = now
            ue.log(f"GARDEN name tower requested {position}")
        elif phase == 6:
            tower = next((b for b in buildings if b.actor_has_tag("NGT_B04_Mesh")), None)
            if not tower:
                assert now - start_age < 26, ("Tower missing after construction", guest.observed_balance())
                return False
            home = tower.get_actor_location()
            probe("Observe")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(home)
            start_age = now
        else:
            own, remote = view(guest), view(host)
            assert now - start_age < 15, (phase, own, remote, guest.get_selection_message())
            assert remote[1:5] == (0, 0, 0, -1), ("private tower data", remote)
            if phase >= 19:
                shells = [ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "NameTowerRemnant") for pc in pcs]
                assert all(len(group) <= 1 for group in shells)
                if phase == 19:
                    if not all(shells) or own[0] or remote[0]:
                        return False
                    fallen = []
                    for wreck, in shells:
                        assert (wreck.get_actor_location() - home).length() < 1
                        assert not any(piece(wreck, name).is_visible() for name in ("Wick", "Ink"))
                        height = piece(wreck, "Spire").get_editor_property("relative_location").z
                        book, cover = [piece(wreck, name).get_editor_property("relative_rotation").pitch for name in ("Book", "Cover")]
                        if height > 410 or book > -75 or cover < 75:
                            return False
                        fallen.append((height, book, cover))
                    ue.log(f"GARDEN name tower spires down and ledgers closed on guest and host {fallen}")
                else:
                    if any(shells):
                        return False
                    assert not any(b.actor_has_tag("NGT_B04_Mesh") for b in buildings)
                    assert own[0] == remote[0] == 0 and own[2:6] == (0, 0, -1, 0)
                    ue.log("GARDEN PIE passed, name tower recovery, private reform, cancellation, visible release and cleanup")
                    return True
            else:
                site, = [b for b in buildings if b.actor_has_tag("NGT_B04_Mesh")]
                server, = [b for b in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmBuilding)
                           if b.actor_has_tag("NGT_B04_Mesh") and (b.get_actor_location() - home).length() < 1]
                sites = (site, server)
                if phase == 7 and (now - start_age < 1.7 or not remote[0] or server.get_editor_property("hidden")
                                   or own[1] < 25 or not all(piece(b, "Wick").is_visible() for b in sites)):
                    return False
                assert not any(b.get_editor_property("hidden") for b in sites)
                states = [pose(b) for b in sites]
                assert not states[1][1], ("private engraving visible on host", states)
                assert all(abs(s[5] - 258) < 1 for s in states), ("ground job raised air ring", states)
                if phase < 17:
                    assert own[0] == remote[0] == 950, (phase, own, remote)
                if phase <= 14 or phase >= 17:
                    assert all(map(closed, states)), ("unconfirmed assembly", phase, states)
                if phase >= 11:
                    assert all(s[0] < 1.3 for s in states), ("replayed collection", phase, states)
                if phase == 7:
                    assert own[2:] == (0, 0, -1, 0, 0) and remote[5:] == (0, 0)
                    for b in sites:
                        for key, z in (("Exit", 0), ("AirExit", 1200)):
                            assert (piece(b, "Base").get_socket_location(key) - home - ue.Vector(0, 550, z)).length() < 1
                    select(home)
                    original = probe("Casualty")
                    start_age = now
                elif phase == 8:
                    if own[5] != 1 or remote[5] != 1:
                        return False
                    assert own[2:5] == (0, 0, -1) and all(s[0] < 1.3 for s in states)
                    ue.log(f"GARDEN name tower ground lamp for {original} in both views {own} {remote}")
                elif phase == 9:
                    if own[2] != original or own[5] or remote[5] or min(s[0] for s in states) <= 1.3:
                        return False
                    assert own[3:5] == (0, -1) and "已入库 1 盏" in guest.get_selection_message()
                    ue.log(f"GARDEN name tower receipt {own} {remote} wick scales {[s[0] for s in states]}")
                    start_age = now
                elif phase == 10:
                    if now - start_age < 1.2 or max(s[0] for s in states) >= 1.3 or states[0][1]:
                        return False
                    click("NGT_A16")
                elif phase == 11:
                    if own[4] < 20 or not states[0][1]:
                        return False
                    assert own[2:4] == (0, original) and own[4] < 80 and not own[6]
                    ue.log(f"GARDEN name tower private reform {own} {states[0]} host {remote} {states[1]}")
                    assert guest.cancel_production()
                elif phase == 12:
                    if own[2] != original or states[0][1]:
                        return False
                    assert own[3:] == (0, -1, 0, 0)
                    start_age = now
                elif phase == 13:
                    assert own[2:] == (original, 0, -1, 0, 0) and not states[0][1] and not remote[6]
                    if now - start_age < 1.1:
                        return False
                    ue.log(f"GARDEN name tower cancelled, same record {original} without collection or release")
                    click("NGT_A16")
                    start_age = now
                elif phase == 14:
                    if own[4] < 85:
                        return False
                    assert own[2:4] == (0, original) and states[0][1] and not own[6]
                    ue.log(f"GARDEN name tower still closed at step {own[4]} of 100 {states}")
                elif phase == 15:
                    if not own[6] or not remote[6]:
                        for observation, state in zip((own, remote), states):
                            assert observation[6] or closed(state), ("release before deployment", observation, state)
                        return False
                    assert own[6] == remote[6] != original and own[2:6] == (0, 0, -1, 0)
                    if not all(abs(s[2] + 43) < 2 and abs(s[3] - 43) < 2 and s[4] < .08 for s in states):
                        return False
                    for pc in pcs:
                        recruit, = [u for u in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)
                                    if u.actor_has_tag("NGT_U03_Mesh") and not u.get_editor_property("hidden")]
                        assert (recruit.get_actor_location() - home - ue.Vector(0, 550, 0)).length() < 1
                    ue.log(f"GARDEN name tower ground release {own[6]} at 550 cm after {now-start_age:.2f}s {states}")
                    start_age = now
                elif phase == 16:
                    if not all(map(closed, states)):
                        return False
                    assert now - start_age < 1.1 and not states[0][1]
                    probe("Hit")
                elif phase == 17:
                    angles = [spire_angle(b) for b in sites]
                    if own[0] != 550 or remote[0] != 550 or min(angles) < .2:
                        return False
                    ue.log(f"GARDEN name tower both peers hit, 550 HP, spire rotations {angles}")
                    start_age = now
                elif phase == 18:
                    if now - start_age < .75 or max(spire_angle(b) for b in sites) > .1:
                        return False
                    assert own[0] == remote[0] == 550 and own[6] == remote[6] != original
                    probe("Destroy")
    elif name_priest_test:
        center = ue.Vector(-100, -11400, 0)
        pcs = (guest, host)

        def priest_command(action, pc=host):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.NamePriestProbe " + action, pc)

        def priest_view(pc):
            priest_command("Read", pc)
            return tuple(ue.SystemLibrary.get_console_variable_int_value("Realm.Priest" + key)
                         for key in ("Count", "Lit", "Lamps", "Cooldown", "Routes", "Stored"))

        def priest_pose(pc):
            seen = {}
            for unit in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit):
                if unit.get_editor_property("hidden") or not unit.actor_has_tag("NGT_U09_Mesh"):
                    continue
                at = unit.get_actor_location() - center
                flank = at.x < -1500
                assert pc == guest or not flank, ("hidden priest rendered", at)
                assert flank not in seen, (seen, at)
                light, = [part for part in unit.get_components_by_class(ue.StaticMeshComponent)
                          if part.component_has_tag("NamePriestCargo")]
                seen[flank] = (light.is_visible(), round(at.x), round(at.y))
            return seen

        if phase == 5:
            priest_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center + ue.Vector(-1200, 800, 0))
            start_age = time.monotonic()
        else:
            views = [priest_view(pc) for pc in pcs]
            poses = [priest_pose(pc) for pc in pcs]
            counts, lit, lamps, cooldowns, routes, stored = map(list, zip(*views))
            assert time.monotonic() - start_age < 25, (phase, views, poses, guest.get_selection_message())
            assert counts[1] <= 1 and lamps[1] <= 2, ("hidden flank in host view", views)
            assert cooldowns[1] == routes[1] == stored[1] == 0, ("private priest data leaked", views)
            assert stored[0] in (0, 1), ("unexpected soul record", views)
            if phase <= 11:
                if counts != [2, 1] or [set(p) for p in poses] != [{False, True}, {False}]:
                    return False
                public = [p[False] for p in poses]
                visible = [p[0] for p in public]
                flank_lit = poses[0][True][0]
                if phase <= 10:
                    assert not flank_lit, ("unassigned flank lamp", poses)
                if phase in (7, 8) and not stored[0]:
                    assert lamps[0] in (2, 3) and lamps[1] in (1, 2), ("unrelated lamp disappeared", views)
            if phase == 6:
                if lamps != [3, 2]:
                    return False
                assert not any(lit + visible + cooldowns + routes + stored), (views, poses)
                select(center)
                assert "右键 6 米" in guest.get_selection_message(), guest.get_selection_message()
                ue.log(f"GARDEN priest empty staff and ground lamps, guest and host {views} {poses}")
                guest.command_at(screen(center - ue.Vector(0, 450, 0)), False, False)
            elif phase == 7:
                if not all(visible) or lit != [1, 1] or lamps != [2, 1]:
                    return False
                assert 0 < cooldowns[0] <= 40 and routes == [1, 0] and stored == [0, 0], views
                assert "携行魂灯" in guest.get_selection_message(), guest.get_selection_message()
                ue.log(f"GARDEN priest pickup and private return route {views} {poses}")
            elif phase == 8:
                if cooldowns[0] or min(p[2] for p in public) < 950:
                    return False
                assert all(visible) and lit == [1, 1] and routes == [1, 0] and not any(stored), (views, poses)
                ue.log(f"GARDEN priest returning after cooldown {views} {poses}")
            elif phase == 9:
                if stored != [1, 0] or any(visible + lit + routes) or any(abs(p[2] - 2100) > 1 for p in public):
                    return False
                assert lamps == [2, 1] and "自动返塔" in guest.get_selection_message(), (views, poses)
                select(center + ue.Vector(450, 2100, 0))
                assert "已入库 1 盏" in guest.get_selection_message(), guest.get_selection_message()
                ue.log(f"GARDEN priest delivered one infantry soul {views} {poses}")
                select(center + ue.Vector(0, 2100, 0))
                guest.command_at(screen(center), False, False)
            elif phase == 10:
                if any(routes) or any(abs(p[2]) > 50 for p in public):
                    return False
                assert not any(lit + visible) and stored == [1, 0] and lamps == [2, 1], (views, poses)
                # Both orders go through the guest controller. Only the eastern carrier is in host sight.
                flank = center - ue.Vector(3200, 0, 0)
                select(flank)
                guest.command_at(screen(flank - ue.Vector(0, 450, 0)), False, False)
                select(center)
                guest.command_at(screen(center + ue.Vector(0, 450, 0)), False, False)
            elif phase == 11:
                if not flank_lit or not all(visible) or lit != [2, 1] or any(lamps):
                    return False
                assert stored == [1, 0] and routes == [2, 0] and 0 < cooldowns[0] <= 40, views
                ue.log(f"GARDEN priest two loaded carriers, one visible to host {views} {poses}")
                priest_command("Intercept")
            else:
                wrecks = [ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "NamePriestRemnant") for pc in pcs]
                losses = [len(group) for group in wrecks]
                assert losses[0] <= 2 and losses[1] <= 1 and stored == [1, 0], (views, losses)
                assert all((actor.get_actor_location() - center).x > -1500 for actor in wrecks[1])
                assert not any(part.is_visible() for group in wrecks for actor in group
                               for part in actor.get_components_by_class(ue.StaticMeshComponent)
                               if part.component_has_tag("NamePriestCargo")), ("wreck still carries cargo", losses)
                if phase == 12:
                    if losses != [2, 1] or lamps != [2, 1] or any(counts + poses):
                        return False
                    priest_command("Verify")
                    assert ue.SystemLibrary.get_console_variable_int_value("Realm.PriestLoss") == 1, views
                    ue.log(f"GARDEN priest intercepted, only each carrier's own lamp remains {views} {losses}")
                else:
                    if any(losses):
                        return False
                    assert not any(counts + poses + lit + cooldowns + routes) and lamps == [2, 1], (views, poses)
                    assert not guest.get_selection_count()
                    ue.log("GARDEN PIE passed, priest pickup, private delivery, intercepted cargo and unseen flank loss")
                    return True
    elif nightmare_test:
        center = ue.Vector(-100, -11400, 0)
        pcs = (guest, host)

        def mare_command(action, pc=host):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.NightmareProbe " + action, pc)

        def mare_view(pc):
            mare_command("Read", pc)
            return tuple(ue.SystemLibrary.get_console_variable_int_value("Realm.Mare" + name)
                         for name in ("Flags", "Cooldown", "First", "Second", "Lamps"))

        def mare_pose(pc):
            poses = []
            for unit in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit):
                if unit.get_editor_property("hidden") or not unit.actor_has_tag("NGT_U07_Mesh"):
                    continue
                at = unit.get_actor_location() - center
                if at.length() > 4000:
                    continue
                pieces = unit.get_components_by_class(ue.StaticMeshComponent)

                def part(name):
                    piece, = [m for m in pieces if m.component_has_tag("Nightmare" + name)]
                    return piece

                body, rider, lance, spear = [part(name) for name in ("Body", "Rider", "Lance", "Javelin")]
                assert body.is_visible() and rider.is_visible() and lance.is_visible(), (pc, at)
                assert pc == guest or at.x > -1500, ("hidden rider rendered by host", at)
                if at.x > -1500:
                    poses.append((lance.get_editor_property("relative_rotation").pitch,
                                  rider.get_editor_property("relative_rotation").pitch,
                                  (spear.get_world_location() - rider.get_world_location()).length()
                                  if spear.is_visible() else None))
            assert len(poses) <= 1, poses
            return poses[0] if poses else None

        if phase == 5:
            mare_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center + ue.Vector(0, 350, 0))
            start_age = time.monotonic()
            original = [dict(shot=False, heading=False, low=False, near=10000., far=0.) for _ in pcs]
        else:
            views = [mare_view(pc) for pc in pcs]
            poses = [mare_pose(pc) for pc in pcs]
            flags = [v[0] for v in views]
            assert time.monotonic() - start_age < 15, (phase, views, poses, original)
            assert flags[0] < 256 and flags[1] < 16, ("unexpected position or hidden rider", views)
            assert views[1][1] in (-1, 0), ("enemy cooldown leaked", views)
            for i, (pose, sample) in enumerate(zip(poses, original)):
                if pose is None:
                    continue
                lance, rider, gap = pose
                sample["shot"] |= bool(flags[i] & 4)
                if phase == 6 and gap is not None:
                    sample["near"] = min(sample["near"], gap)
                    sample["far"] = max(sample["far"], gap)
                if phase == 7:
                    sample["heading"] |= bool(flags[i] & 8) and (i == 1 or bool(flags[i] & 128))
                    sample["low"] |= lance < -12 and rider < -8
            if phase == 6:
                if not all(poses) or [f & ~4 for f in flags] != [17, 1]:
                    return False
                if not all(s["shot"] and s["far"] - s["near"] > 100 for s in original):
                    return False
                if any(abs(p[0]) > 10 for p in poses) or views[0][2:] != views[1][2:]:
                    return False
                for _, cooldown, first, second, lamps in views:
                    assert cooldown == 0 and lamps == 0, views
                    assert (3000 - first) % 24 == 0 and (3001 - second) % 24 == 0, views
                ue.log(f"GARDEN nightmare ordinary javelin, guest and host {views} {original}")
                mare_command("Cast")
            elif phase == 7:
                if not all(s["heading"] and s["low"] for s in original):
                    return False
                assert [f & 51 for f in flags] == [51, 3] and 0 < views[0][1] <= 380, views
                ue.log(f"GARDEN nightmare 700 cm landing and lowered lances, guest and host {views} {poses}")
            elif phase == 8:
                if not all(poses) or any(abs(p[0]) > 10 for p in poses) or views[0][1] > 355:
                    return False
                if views[0][2:] != views[1][2:]:
                    return False
                assert [f & ~4 for f in flags] == [51, 3] and 0 < views[0][1] <= 355, views
                for _, _, first, second, lamps in views:
                    # Only the earliest contact may lose 45 in addition to 24-point automatic shots.
                    assert lamps == 0 and 0 < first <= 2955 and 0 < second <= 3001, views
                    assert (2955 - first) % 24 == 0 and (3001 - second) % 24 == 0, views
                ue.log(f"GARDEN nightmare 45 on first contact only, recovered lances {views} {poses}")
                mare_command("Destroy")
            else:
                counts = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "NightmareRemnant"))
                          for pc in pcs]
                assert counts[0] <= 2 and counts[1] <= 1, counts
                if phase == 9:
                    if counts != [2, 1] or [v[4] for v in views] != [2, 1]:
                        return False
                    ue.log(f"GARDEN nightmare visible remnants and lamps, guest and host {counts} {views}")
                else:
                    if any(counts) or any(poses):
                        return False
                    assert flags == [0, 0] and [v[1] for v in views] == [-1, -1], views
                    assert [v[4] for v in views] == [2, 1], views
                    ue.log("GARDEN PIE passed, nightmare javelin, first contact, private cooldown and hidden flank loss")
                    return True
    elif night_infantry:
        center = ue.Vector(-100, -11400, 0)
        pcs = (guest, host)

        def night_command(action, pc=host):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.NightInfantryProbe " + action, pc)

        def night_view(pc):
            night_command("Read", pc)
            return tuple(ue.SystemLibrary.get_console_variable_int_value("Realm.Night" + name)
                         for name in ("Flags", "Soldiers", "Health", "Lamps"))

        def night_pose(pc):
            bodies, links, gaps = 0, [], {}
            for unit in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit):
                if unit.get_editor_property("hidden") or (unit.get_actor_location() - center).length() > 4500:
                    continue
                pieces = unit.get_components_by_class(ue.StaticMeshComponent)

                def part(tag):
                    return next((m for m in pieces if m.component_has_tag("Night" + tag)), None)

                body = part("Body")
                if not body or not body.is_visible():
                    continue
                bodies += 1
                link = part("Link")
                if link and link.is_visible():
                    links.append((unit.get_actor_location() - center - ue.Vector(-740, 0, 0)).length())
                kind = next((i for i in (3, 4, 5) if unit.actor_has_tag(f"NGT_U0{i}_Mesh")), None)
                if kind and (unit.get_actor_location() - center).length() < 800:
                    bolt, weapon = part("Bolt"), part("Weapon")
                    assert bolt and weapon and weapon.is_visible(), (kind, bolt, weapon)
                    if bolt.is_visible():
                        gaps[kind] = (bolt.get_world_location() - weapon.get_world_location()).length()
            return bodies, len(links) if all(d < 5 for d in links) else -1, gaps

        # Low byte contains the three roles, shield wall, two cooldowns and two target effects.
        squad, wall, cooldowns, effects = 7, 8, 48, 192
        if phase == 5:
            night_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
            original = [dict(shots=0, casts=0, travel={}) for _ in pcs]
        else:
            views = [night_view(pc) for pc in pcs]
            poses = [night_pose(pc) for pc in pcs]
            flags = [v[0] for v in views]
            assert time.monotonic() - start_age < 20, (phase, views, poses, original)
            assert not flags[1] & cooldowns, ("enemy cooldown leaked", views)
            if phase == 6:
                if [v[:2] for v in poses] != [(5, 1), (5, 1)] or any(f & 255 != (squad | wall) for f in flags):
                    return False
                assert all(v[1:] == (5, 5000, 0) for v in views), views
                ue.log(f"GARDEN night wall with two neighbours, guest and host {views}")
                night_command("Hit")
            elif phase == 7:
                if any(v[2] != 4910 for v in views):
                    return False
                assert [v[:2] for v in poses] == [(5, 1), (5, 1)], poses
                ue.log(f"GARDEN night wall reduced 100 to 90 {views}")
                night_command("Separate")
            elif phase == 8:
                if [v[1:] for v in views] != [(5, 4810, 0), (3, 4810, 0)] or any(f & 255 != squad for f in flags):
                    return False
                if [v[:2] for v in poses] != [(5, 0), (3, 0)]:
                    return False
                ue.log(f"GARDEN night open shields took 100, two flankers out of host sight {views}")
                night_command("Cast")
            elif phase in (9, 10):
                assert [v[:2] for v in poses] == [(5, 0), (3, 0)], poses
                assert [v[1:] for v in views] == [(5, 4810, 0), (3, 4810, 0)], views
                for i, (_, _, gaps) in enumerate(poses):
                    original[i]["shots"] |= (flags[i] >> 8) & 7
                    original[i]["casts"] |= (flags[i] >> 10) & 6
                    for kind, gap in gaps.items():
                        travel = original[i]["travel"]
                        lo, hi = travel.get(kind, (gap, gap))
                        travel[kind] = min(lo, gap), max(hi, gap)
                if phase == 9:
                    if [f & 255 for f in flags] != [squad | cooldowns | effects, squad | effects]:
                        return False
                    if not all(s["casts"] == 6 for s in original):
                        return False
                    ue.log(f"GARDEN night private cooldowns, shared northward casts, shatter and 25% slow aloft {views}")
                else:
                    if [f & 255 for f in flags] != [squad | cooldowns, squad]:
                        return False
                    assert not any(f >> 11 for f in flags), views
                    for sample in original:
                        assert sample["shots"] == 7, original
                        assert set(sample["travel"]) == {3, 4, 5}, original
                        assert all(hi - lo > 100 for lo, hi in sample["travel"].values()), original
                    ue.log(f"GARDEN night effects expired, both views saw all three roles fire {original}")
                    night_command("Destroy")
            else:
                counts = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "NightInfantryRemnant"))
                          for pc in pcs]
                assert counts[0] <= 5 and counts[1] <= 3, counts
                if phase == 11:
                    if counts != [5, 3] or [v[3] for v in views] != [5, 3]:
                        return False
                    ue.log(f"GARDEN night visible losses and lamps, guest and host {counts} {views}")
                else:
                    if any(counts) or any(pose[0] for pose in poses):
                        return False
                    assert views == [(0, 0, -1, 5), (0, 0, -1, 3)], views
                    ue.log("GARDEN PIE passed, night infantry wall, skills, hidden flank losses and independent lamps")
                    return True
    elif emerald_infantry:
        center = ue.Vector(-100, -11400, 0)
        pcs = [guest, host]

        def probe(pc, action):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.EmeraldProbe " + action, pc)
            return ue.SystemLibrary.get_console_variable_int_value("Realm.EmeraldSample")

        def visible_parts(pc, tag):
            return [m for a in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)
                    if (a.get_actor_location() - center).length() < 850 and not a.get_editor_property("hidden")
                    for m in a.get_components_by_class(ue.StaticMeshComponent)
                    if m.component_has_tag(tag) and m.is_visible()]

        if phase == 5:
            probe(host, "Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
            original = [False, False]
        else:
            flags = [probe(pc, "Read") for pc in pcs]
            assert time.monotonic() - start_age < 12, (phase, flags, original)
            assert not flags[1] & (56 | 128 | 256 | 512) and not flags[0] & 256, flags
            assert not visible_parts(host, "EmeraldExtra"), "hidden shot leaked to host"
            if phase == 6:
                if flags[0] & 135 != 135 or flags[1] != 7 or any(len(visible_parts(pc, "EmeraldBody")) != 3 for pc in pcs):
                    return False
                probe(host, "Cast")
                ue.log(f"GARDEN emerald infantry present, only guest sees flanking targets {flags}")
            elif phase == 7:
                original[0] |= bool(flags[0] & 512)
                original[1] |= bool(visible_parts(guest, "EmeraldExtra"))
                if not all(original) or flags[0] & 95 != 95 or flags[1] != 71:
                    return False
                if any(len(visible_parts(pc, "EmeraldRootL")) != 1 for pc in pcs):
                    return False
                ue.log(f"GARDEN emerald private volley, private cooldowns and shared roots {flags}")
                probe(host, "Destroy")
            else:
                counts = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "EmeraldInfantryRemnant"))
                          for pc in pcs]
                original = counts
                if phase == 8:
                    if counts != [3, 3]:
                        return False
                    ue.log(f"GARDEN emerald visible fallen infantry {counts}")
                else:
                    if any(counts) or any(f & 7 for f in flags):
                        return False
                    ue.log("GARDEN PIE passed, emerald infantry shared roots, hidden volley and cleanup")
                    return True
    elif taixu_infantry:
        center = ue.Vector(-100, -11400, 0)
        pcs = [guest, host]

        def probe(pc, action):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.TaixuProbe " + action, pc)
            return ue.SystemLibrary.get_console_variable_int_value("Realm.TaixuSample")

        if phase == 5:
            probe(host, "Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
        else:
            flags = [probe(pc, "Read") for pc in pcs]
            assert time.monotonic() - start_age < 10, (phase, flags, original)
            assert not flags[1] & 56, flags
            if phase == 6:
                if flags != [7, 7]:
                    return False
                probe(host, "Cast")
                ue.log("GARDEN taixu infantry visible to both")
            elif phase == 7:
                if flags != [2047, 1991]:
                    return False
                ue.log(f"GARDEN taixu three headings, private cooldowns, armor and airborne slow {flags}")
            elif phase == 8:
                for pc in pcs:
                    actors = ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)
                    bodies = [m for a in actors if (a.get_actor_location() - center).length() < 850
                              for m in a.get_components_by_class(ue.StaticMeshComponent)
                              if m.component_has_tag("TaixuBody")]
                    if len(bodies) != 3 or any(abs(m.get_world_rotation().yaw - 90) > 3 for m in bodies):
                        return False
                if flags != [1599, 1543]:
                    return False
                ue.log(f"GARDEN both views turn north and clear cast cues {flags}")
                probe(host, "Destroy")
            else:
                counts = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "TaixuInfantryRemnant"))
                          for pc in pcs]
                original = counts
                if phase == 9:
                    if counts != [3, 3]:
                        return False
                    ue.log(f"GARDEN taixu visible fallen infantry {counts}")
                else:
                    if any(counts) or any(f & 511 for f in flags):
                        return False
                    ue.log("GARDEN PIE passed, taixu infantry shared motion and cleanup")
                    return True
    elif bloom_test:
        center = ue.Vector(-100, -11400, 0)
        pcs = [guest, host]
        now = ue.GameplayStatics.get_time_seconds(host.get_world())

        def bloom_command(action, pc=host):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.WorldBloomProbe " + action, pc)

        def bloom_view(pc):
            bloom_command("Read", pc)
            return tuple(ue.SystemLibrary.get_console_variable_int_value("Realm.Bloom" + name)
                         for name in ("Cooldown", "Health", "Area", "Ward"))

        def bloom_actor(pc, tag):
            actors = [a for a in ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), tag)
                      if (a.get_actor_location() - center).length() < 5]
            assert len(actors) <= 1, (tag, actors)
            if actors and tag == "BloomRemnant":
                assert not actors[0].get_editor_property("hidden"), actors
            return actors[0] if actors else None

        def bloom_part(actor, name):
            part, = [p for p in actor.get_components_by_class(ue.StaticMeshComponent)
                     if p.component_has_tag("Bloom" + name)]
            return part

        def bloom_pose(actor):
            petal = bloom_part(actor, "Petal0")
            bowl = bloom_part(actor, "Bowl")
            heart = bloom_part(actor, "Heart")
            seeds = bloom_part(actor, "Seeds")
            assert heart.does_socket_exist("Emitter")
            rise = seeds.get_world_location().z - heart.get_socket_location("Emitter").z
            return (petal.get_editor_property("relative_rotation").pitch,
                    bowl.get_editor_property("relative_rotation").roll, seeds.is_visible(), rise)

        if phase == 5:
            bloom_command("Stage")
            for pc in pcs:
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = now
        else:
            sites = [bloom_actor(pc, "EMR_B12_Mesh") for pc in pcs]
            wrecks = [bloom_actor(pc, "BloomRemnant") for pc in pcs]
            views = [bloom_view(pc) for pc in pcs]
            assert now - start_age < 32, (phase, views, sites, wrecks)
            cooldown, hp, area, ward = views[0]
            enemy_cd, enemy_hp, enemy_area, enemy_ward = views[1]
            if phase <= 11:
                assert not any(wrecks), wrecks
                visible = all(a and not a.get_editor_property("hidden") for a in sites)
                if phase == 6 and (not visible or min(cooldown, hp, enemy_cd, enemy_hp) < 0):
                    return False
                assert visible and min(cooldown, hp, enemy_hp, area) >= 0, (phase, views, sites)
                assert (enemy_cd, enemy_area, enemy_ward) == (0, 0, 0), views
                poses = [bloom_pose(site) for site in sites]
                pitch, roll, seeds, rise = poses[0]
                assert not poses[1][2], poses
                if phase == 6 and now - start_age < 2.6:
                    return False
                if phase < 11:
                    assert -12 <= poses[1][0] <= -2 and all(abs(p[1]) < .2 for p in poses), poses
                if phase <= 7:
                    assert not seeds and (hp, area, ward, enemy_hp) == (113, 0, 0, 113), (views, poses)
                if area:
                    # The 12 one-second pulses and the three-minute cooldown start on the same simulation step.
                    assert 0 < area <= 240 and cooldown == 3360 + area, views
                    assert hp == 113 + ((240 - area) // 20) * 60 and (ward or area == 240), views
            if phase == 6:
                if not all(bloom_part(site, tag).is_visible() for site in sites
                           for tag in ("Base", "Stump", "Bowl", "Heart", *(f"Petal{i}" for i in range(8)))):
                    return False
                assert cooldown > 3400 and -12 <= pitch <= -2, (poses, views)
                ue.log(f"GARDEN bloom initial guest and host {poses} views {views}")
                bloom_command("Charge")
            elif phase == 7:
                if cooldown or pitch > -40:
                    return False
                assert -50 <= pitch <= -40, poses
                ue.log(f"GARDEN bloom charged guest and host {poses} views {views}")
                bloom_command("Cast")
                start_age = now
                original = None
            elif phase == 8:
                assert now - start_age < 4, (views, poses)
                if not area or not seeds:
                    return False
                assert area >= 210, views
                ue.log(f"GARDEN bloom seed release guest and host {poses} views {views}")
            elif phase == 9:
                assert area and seeds, (views, poses)
                if rise < 300:
                    return False
                ue.log(f"GARDEN bloom seeds above emitter {rise:.1f} cm, guest and host {views}")
            elif phase == 10:
                if area > 184:
                    return False
                assert not seeds and -14 <= pitch <= -2 and 3300 < cooldown < 3550, (poses, views)
                if area:
                    if hp == enemy_hp and hp > 113 and hp != original:
                        ue.log(f"GARDEN bloom healing guest and host {views}, petals closed {poses}")
                        original = hp
                    return False
                if ward or enemy_hp != hp:
                    return False
                assert original is not None and hp == 833 and now - start_age >= 11.8, views
                ue.log(f"GARDEN bloom expired after twelve heals, guest and host {views}")
                bloom_command("Hit")
            elif phase == 11:
                assert hp == enemy_hp == 833 and not area and not ward and not seeds, views
                if any(abs(p[1] - 12) > 1 for p in poses):
                    return False
                ue.log(f"GARDEN bloom damaged guest and host {poses}")
                bloom_command("Destroy")
                start_age = now
            elif phase == 12:
                assert now - start_age < 3, (sites, wrecks)
                if not all(wrecks):
                    return False
                lifetimes = [w.get_game_time_since_creation() + w.get_life_span() for w in wrecks]
                assert all(abs(t - 2) < .2 for t in lifetimes), lifetimes
                assert not any(bloom_part(w, "Seeds").is_visible() for w in wrecks)
                rolls = [bloom_part(w, "Bowl").get_editor_property("relative_rotation").roll for w in wrecks]
                if min(rolls) < 65:
                    return False
                ue.log(f"GARDEN bloom collapsed guest and host {rolls}, lifetimes {lifetimes}")
            elif phase == 13:
                assert now - start_age < 3.5, (sites, wrecks)
                if any(sites) or any(wrecks) or cooldown != -1 or enemy_cd != -1:
                    return False
                assert views == [(-1, 833, 0, 0)] * 2, views
                ue.log("GARDEN PIE passed, private world bloom, shared healing, expiry and wreck cleanup")
                return True
    elif shrine_test:
        center = ue.Vector(-100, -11400, 0)

        def shrine(pc):
            return next((a for a in ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "TAI_B12_Mesh")
                         if (a.get_actor_location() - center).length() < 1500 and not a.get_editor_property("hidden")), None)

        def shrine_part(site, tag):
            part, = [p for p in site.get_components_by_class(ue.StaticMeshComponent) if p.component_has_tag(tag)]
            return part

        if phase == 5:
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.StageHeavenShrine", host)
            for pc in (guest, host):
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
        elif phase <= 11:
            sites = [shrine(pc) for pc in (guest, host)]
            assert time.monotonic() - start_age < 36, (phase, sites)
            if not all(sites):
                return False
            masks = [sum(1 << i for i in range(4) if shrine_part(site, f"ShrineSeal{i}").is_visible())
                     for site in sites]
            if phase == 6:
                assert masks == [0, 0], masks
                ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.CastHeavenShrine", host)
                ue.log("GARDEN shrine unlit before cast on both seats")
            else:
                left = 11 - phase
                wanted = (1 << left) - 1
                if masks != [wanted, wanted]:
                    return False
                if left:
                    offsets = [shrine_part(site, "ShrineSword").get_socket_location("Emitter") -
                               site.get_actor_location() for site in sites]
                    if any(abs(d.x) > 2 or abs(d.y) > 2 or abs(d.z-1042) > 2 for d in offsets):
                        return False
                ue.SystemLibrary.execute_console_command(host.get_world(), f"Realm.CheckHeavenShrine {left}", host)
                sample = ue.SystemLibrary.get_console_variable_int_value("Realm.HeavenShrineSample")
                if sample != left:
                    return False
                ue.log(f"GARDEN shrine remaining {left} masks {masks} health {5000 - (4-left)*380}")
                if not left:
                    ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.DestroyHeavenShrine", host)
                    start_age = time.monotonic()
        else:
            counts = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "ShrineRemnant"))
                      for pc in (guest, host)]
            assert time.monotonic() - start_age < 8, (phase, counts)
            if phase == 12:
                if counts != [1, 1]:
                    return False
                ue.log("GARDEN both seats see falling shrine")
            elif phase == 13:
                if any(counts):
                    return False
                assert not any(shrine(pc) for pc in (guest, host))
                ue.log("GARDEN PIE passed, guest shrine four strikes, shared seals and wreck cleanup")
                return True
    elif observatory_test:
        center = ue.Vector(-100, -11400, 0)

        def observatory(pc):
            return next((a for a in ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "ARC_B12_Mesh")
                         if (a.get_actor_location() - center).length() < 1500 and not a.get_editor_property("hidden")), None)

        def optics(site, tag):
            part, = [p for p in site.get_components_by_class(ue.StaticMeshComponent) if p.component_has_tag(tag)]
            return part

        if phase == 5:
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.StageObservatory", host)
            for pc in (guest, host):
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
        elif phase <= 13:
            sites = [observatory(pc) for pc in (guest, host)]
            assert time.monotonic() - start_age < 36, (phase, sites)
            if not all(sites):
                return False
            masks = [sum(1 << i for i in range(6) if optics(site, f"ObservatoryMark{i}").is_visible())
                     for site in sites]
            if phase == 6:
                assert masks == [0, 0], masks
                ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.CastObservatory", host)
                ue.log("GARDEN observatory unlit before cast on both seats")
            else:
                left = 13 - phase
                wanted = (1 << left) - 1
                if masks != [wanted, wanted]:
                    return False
                if left:
                    offsets = [optics(site, "ObservatoryScope").get_socket_location("Emitter") -
                               site.get_actor_location() for site in sites]
                    if any(abs(d.x) > 2 or d.y < 240 for d in offsets):
                        return False
                ue.SystemLibrary.execute_console_command(host.get_world(), f"Realm.CheckObservatory {left}", host)
                sample = ue.SystemLibrary.get_console_variable_int_value("Realm.ObservatorySample")
                if sample != left:
                    return False
                ue.log(f"GARDEN observatory remaining {left} masks {masks} health {5000 - (6-left)*320}")
                if not left:
                    ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.DestroyObservatory", host)
                    start_age = time.monotonic()
        else:
            counts = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "ObservatoryRemnant"))
                      for pc in (guest, host)]
            assert time.monotonic() - start_age < 8, (phase, counts)
            if phase == 14:
                if counts != [1, 1]:
                    return False
                ue.log("GARDEN both seats see shattered telescope")
            elif phase == 15:
                if any(counts):
                    return False
                assert not any(observatory(pc) for pc in (guest, host))
                ue.log("GARDEN PIE passed, observatory six batches, shared optics and wreck cleanup")
                return True
    elif arc_gate_test:
        center = ue.Vector(-100, -11400, 0)

        def gate_actor(pc, tag):
            return next((a for a in ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), tag)
                         if (a.get_actor_location() - center).length() < 1900 and not a.get_editor_property("hidden")), None)

        def gate_piece(actor, tag):
            part, = [p for p in actor.get_components_by_class(ue.StaticMeshComponent) if p.component_has_tag(tag)]
            return part

        if phase == 5:
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestArcGate", host)
            for pc in (host, guest):
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
        elif phase >= 11:
            counts = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), tag))
                      for pc in (guest, host) for tag in ("HighCollegeRemnant", "SpatialBeaconRemnant")]
            assert time.monotonic() - start_age < 7, (phase, counts)
            if phase == 11:
                if counts != [1, 1, 1, 1]:
                    return False
                ue.log("GARDEN both seats see collapsed courts and rings")
            elif phase == 12:
                if any(counts):
                    return False
                assert all(not gate_actor(pc, tag) for pc in (guest, host) for tag in ("ARC_B11_Mesh", "ARC_B10_Mesh"))
                ue.log("GARDEN PIE passed, arc gate private march, public deployment and visible wrecks")
                return True
        else:
            assert time.monotonic() - start_age < 22, phase
            sites = [gate_actor(pc, "ARC_B11_Mesh") for pc in (guest, host)]
            towers = [gate_actor(pc, "ARC_B10_Mesh") for pc in (guest, host)]
            if not all(sites + towers):
                return False
            doors = [gate_piece(s, "HighCollegeGateR").get_editor_property("relative_location").x for s in sites]
            stones = [gate_piece(s, "HighCollegeStone0").get_editor_property("relative_location").z for s in sites]
            assert abs(doors[1] - 80) < 1 and stones[1] < 680, (doors, stones)
            if phase == 6:
                lenses = [gate_piece(s, "SpatialBeaconLens").get_editor_property("relative_location").z for s in towers]
                if min(map(abs, lenses)) < 38:
                    return False
                ue.log(f"GARDEN both seats survey {lenses}")
            elif phase == 7:
                if doors[0] < 212 or stones[0] < 775:
                    return False
                ue.log(f"GARDEN owner and observer doors {doors} stone {stones}")
            elif phase in (8, 9):
                units = [gate_actor(pc, "ARC_U14_Mesh") for pc in (guest, host)]
                if not all(units):
                    return False
                offsets = [gate_piece(u, "ColossusBody").get_world_location().y - center.y for u in units]
                if phase == 8:
                    assert offsets[0] < 530 and abs(offsets[1] - 750) < 35, offsets
                    ue.log(f"GARDEN owner march and observer spawn {offsets}")
                else:
                    if abs(offsets[0] - 750) > 8 or doors[0] > 81:
                        return False
                    assert abs(offsets[1] - offsets[0]) < 15, offsets
                    ue.log(f"GARDEN deployed on both seats {offsets}")
            elif phase == 10:
                ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.FinishArcGate", host)
                start_age = time.monotonic()
    elif arc_sky_test:
        center = ue.Vector(-100, -11400, 0)

        def sky_actor(pc, tag):
            return next((a for a in ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), tag)
                         if (a.get_actor_location() - center).length() < 1900 and not a.get_editor_property("hidden")), None)

        def sky_piece(actor, tag):
            part, = [p for p in actor.get_components_by_class(ue.StaticMeshComponent) if p.component_has_tag(tag)]
            return part

        if phase == 5:
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestArcSky", host)
            for pc in (host, guest):
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
        elif phase >= 11:
            counts = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), tag))
                      for pc in (guest, host) for tag in ("SkyAltarRemnant", "StormSpireRemnant")]
            assert time.monotonic() - start_age < 7, (phase, counts)
            if phase == 11:
                if counts != [1, 1, 1, 1]:
                    return False
                ue.log("GARDEN both seats see fallen platforms and broken forks")
            elif phase == 12:
                if any(counts):
                    return False
                assert all(not sky_actor(pc, tag) for pc in (guest, host) for tag in ("ARC_B08_Mesh", "ARC_B09_Mesh"))
                ue.log("GARDEN PIE passed, arc sky private launch, shared discharge and visible wrecks")
                return True
        else:
            assert time.monotonic() - start_age < 22, phase
            sites = [sky_actor(pc, "ARC_B08_Mesh") for pc in (guest, host)]
            towers = [sky_actor(pc, "ARC_B09_Mesh") for pc in (guest, host)]
            if not all(sites + towers):
                return False
            rims = [sky_piece(site, "SkyAltarRimR").get_editor_property("relative_location").x for site in sites]
            assert abs(rims[1] - 412) < 1, rims
            if phase == 6:
                if not all(sky_piece(tower, "StormSegment0").is_visible() and
                           sky_piece(tower, "StormSegment5").is_visible() for tower in towers):
                    return False
                ue.log("GARDEN both seats see the air defence discharge")
            elif phase == 7:
                if rims[0] < 510:
                    return False
                ue.log(f"GARDEN owner and observer rim X {rims}")
            elif phase in (8, 9):
                birds = [sky_actor(pc, "ARC_U10_Mesh") for pc in (guest, host)]
                if not all(birds):
                    return False
                heights = [sky_piece(bird, "AerieBody").get_world_location().z for bird in birds]
                if phase == 8:
                    assert heights[0] < 840 and heights[1] > 1140, heights
                    ue.log(f"GARDEN owner climb versus observed spawn {heights}")
                else:
                    if min(heights) < 1160 or rims[0] > 413:
                        return False
                    ue.log(f"GARDEN flight level both sides {heights}")
            elif phase == 10:
                ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.FinishArcSky", host)
                start_age = time.monotonic()
    elif industry_test:
        center = ue.Vector(-100, -11400, 0)

        def find_industry(pc, tag):
            return next((a for a in ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), tag)
                         if (a.get_actor_location() - center).length() < 1400 and not a.get_editor_property("hidden")), None)

        def moving(actor, tag):
            part, = [p for p in actor.get_components_by_class(ue.StaticMeshComponent) if p.component_has_tag(tag)]
            return part

        if phase == 5:
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestIndustry", host)
            for pc in (host, guest):
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
        elif phase >= 11:
            counts = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), tag))
                      for pc in (guest, host) for tag in ("ArchiveHallRemnant", "GolemWorksRemnant")]
            assert time.monotonic() - start_age < 7, (phase, counts)
            if phase == 11:
                if counts != [1, 1, 1, 1]:
                    return False
                ue.log("GARDEN both seats see the falling wheel and detached hoop")
            elif phase == 12:
                if any(counts):
                    return False
                assert all(not find_industry(pc, tag) for pc in (guest, host) for tag in ("ARC_B06_Mesh", "ARC_B07_Mesh"))
                ue.log("GARDEN PIE passed, industry private research, production and visible wrecks")
                return True
        else:
            assert time.monotonic() - start_age < 26, phase
            labs = [find_industry(pc, "ARC_B06_Mesh") for pc in (guest, host)]
            sites = [find_industry(pc, "ARC_B07_Mesh") for pc in (guest, host)]
            if not all(labs + sites):
                return False
            bookmarks = [moving(a, "ArchiveHallBookmark").is_visible() for a in labs]
            hands = [moving(a, "GolemWorksHandR").get_editor_property("relative_location").x for a in sites]
            gates = [moving(a, "GolemWorksGateR").get_editor_property("relative_location").x for a in sites]
            assert not bookmarks[1] and abs(hands[1] - 366) < 1 and abs(gates[1] - 82) < 1, (bookmarks, hands, gates)
            if phase == 6:
                if not bookmarks[0]:
                    return False
                ue.log(f"GARDEN upgrade bookmarks owner and observer {bookmarks}")
                ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestIndustryOrder", host)
            elif phase == 7:
                if hands[0] > 330:
                    return False
                ue.log(f"GARDEN workshop wrists {hands}")
            elif phase == 8:
                if gates[0] < 230:
                    return False
                ue.log(f"GARDEN workshop gates {gates}")
            elif phase == 9:
                if gates[0] > 83 or not all(find_industry(pc, "ARC_U06_Mesh") for pc in (guest, host)):
                    return False
                ue.log("GARDEN both seats see the deployed golem")
            elif phase == 10:
                ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.FinishIndustry", host)
                start_age = time.monotonic()
    elif towers_test:
        center = ue.Vector(-100, -11400, 0)

        def find_tower_actor(pc, tag):
            return next((actor for actor in ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), tag)
                         if (actor.get_actor_location() - center).length() < 1400 and not actor.get_editor_property("hidden")), None)

        def parts(actor, tag):
            return [m for m in actor.get_components_by_class(ue.StaticMeshComponent) if m.component_has_tag(tag)]

        def dial(actor):
            ticks = parts(actor, "ReservoirGauge")
            assert len(ticks) == 30
            return sum(tick.is_visible() for tick in ticks)

        def light(gun):
            ray, = parts(gun, "PrismBeam")
            return ray.is_visible()

        if phase == 5:
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestArcTowers", host)
            for pc in (host, guest):
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
        elif phase >= 11:
            counts = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), tag))
                      for pc in (guest, host) for tag in ("ReservoirRemnant", "PrismRemnant")]
            assert time.monotonic() - start_age < 7, (phase, counts)
            if phase == 11:
                if counts != [1, 1, 1, 1]:
                    return False
                ue.log("GARDEN both players see falling rings and prism fragments")
            elif phase == 12:
                if any(counts) or guest.observed_elements():
                    return False
                assert all(not find_tower_actor(pc, tag) for pc in (guest, host) for tag in ("ARC_B04_Mesh", "ARC_B05_Mesh"))
                ue.log("GARDEN PIE passed, towers reserve privacy, spell mirrors, shared ray and wrecks")
                return True
        else:
            assert time.monotonic() - start_age < 32, (phase, guest.get_selection_message(), guest.observed_elements())
            stores = [find_tower_actor(pc, "ARC_B04_Mesh") for pc in (guest, host)]
            guns = [find_tower_actor(pc, "ARC_B05_Mesh") for pc in (guest, host)]
            if not all(stores + guns):
                return False
            assert not dial(stores[1]), "Observer sees guest energy"
            if phase == 6:
                if not all(light(gun) for gun in guns):
                    return False
                ue.log("GARDEN both seats see a beam to the host collector")
            elif phase == 7:
                if guest.observed_elements() < 4 or dial(stores[0]) != guest.observed_elements():
                    return False
                ue.log(f"GARDEN owner divisions {dial(stores[0])}, observer {dial(stores[1])}")
                select(find_tower_actor(guest, "ARC_U03_Mesh").get_actor_location())
            elif phase == 8:
                if frames - last < 15:
                    return False
                assert guest.cast_element_at(screen(center + ue.Vector(-500, 600, 0)))
            elif phase == 9:
                signs = [parts(site, f"ReservoirSymbol{i}")[0].get_editor_property("static_mesh").get_name()
                         for site in stores for i in range(3)]
                if signs != ["ARC_B04_Drop"] * 6 or dial(stores[0]) or guest.observed_elements():
                    return False
                ue.log("GARDEN water mirrors on both sides, four points spent")
            elif phase == 10:
                ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.FinishArcTowers", host)
                start_age = time.monotonic()
    elif campus_test:
        def find(pc, tag):
            return next((a for a in ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), tag)
                         if not a.get_editor_property("hidden")), None)

        def piece(actor, tag):
            mesh, = [m for m in actor.get_components_by_class(ue.StaticMeshComponent) if m.component_has_tag(tag)]
            return mesh

        if phase == 5:
            home = find(guest, "ARC_B01_Mesh").get_actor_location()
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.ObserveCampus", host)
            start_age = time.monotonic()
        elif phase >= 15:
            counts = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), tag))
                      for pc in (host, guest) for tag in ("PurifierRemnant", "AcademyRemnant")]
            assert time.monotonic() - start_age < 6, (phase, counts)
            if phase == 15:
                if counts != [1, 1, 1, 1]:
                    return False
                ue.log("GARDEN both clients see falling arches and crystal fragments")
            elif phase == 16:
                if any(counts):
                    return False
                assert all(not find(pc, tag) for pc in (host, guest) for tag in ("ARC_B02_Mesh", "ARC_B03_Mesh"))
                ue.log("GARDEN PIE passed, campus delivery, private gates and visible destruction")
                return True
        else:
            assert time.monotonic() - start_age < 65, (phase, guest.get_selection_message())
            tower, other = (find(pc, "ARC_B02_Mesh") for pc in (guest, host))
            if not tower or not other:
                return False
            assert abs(piece(other, "PurifierTray").get_editor_property("relative_location").y - 267) < .1
            assert not piece(other, "PurifierRecruit").is_visible()
            if phase == 6:
                workers = [u for u in units if u.actor_has_tag("ARC_U01_Mesh")]
                if len(workers) != 2:
                    return False
                worker = min(workers, key=lambda u: u.get_actor_location().x)
                point = worker.get_actor_location()
                select(point)
                mines = ue.GameplayStatics.get_all_actors_of_class(guest.get_world(), ue.RealmDeposit)
                mine = min(mines, key=lambda m: (m.get_actor_location() - point).length())
                guest.command_at(screen(mine.get_actor_location()), False, False)
            elif phase == 7:
                click("ARC_B03")
                assert guest.confirm_building(screen(school_site("B03")))
            elif phase == 8:
                tray = piece(tower, "PurifierTray").get_editor_property("relative_location").y
                if tray < 342:
                    return False
                ue.log(f"GARDEN owner tray {tray:.1f}, observer tray 267")
            else:
                school, server = (find(pc, "ARC_B03_Mesh") for pc in (guest, host))
                if not school or not server:
                    if time.monotonic() - start_age > 27:
                        raise AssertionError((school, server, guest.observed_balance(), guest.get_selection_message()))
                    return False

                def doors(site):
                    return [piece(site, f"AcademyDoor{i}").get_editor_property("relative_scale3d").z for i in range(3)]

                assert min(doors(server)) > .99 and not piece(server, "AcademyRecruit").is_visible()
                if phase == 9:
                    select(school.get_actor_location())
                elif phase == 10:
                    click("ARC_U03")
                elif phase == 11:
                    if doors(school)[0] > .65:
                        return False
                    assert doors(school)[2] > .99
                    ue.log(f"GARDEN guest opens first portal {doors(school)}, observer {doors(server)}")
                elif phase == 12:
                    if not piece(school, "AcademyRecruit").is_visible() or max(doors(school)) > .1:
                        return False
                    ue.log("GARDEN preview visible only to guest")
                elif phase == 13:
                    recruit = find(guest, "ARC_U03_Mesh")
                    if not recruit:
                        return False
                    assert (recruit.get_actor_location() - school.get_actor_location() - ue.Vector(0, 550, 0)).length() < 1
                    select(recruit.get_actor_location())
                elif phase == 14:
                    if min(doors(school)) < .99:
                        return False
                    ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.FinishCampus", host)
                    start_age = time.monotonic()
    elif colossus_test:
        center = ue.Vector(-100, -11400, 0)
        if phase == 5:
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestColossi", host)
            for pc in (guest, host):
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
        else:
            def find(pc, tag):
                return next((u for u in ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), tag)
                             if (u.get_actor_location() - center).length() < 1350 and not u.get_editor_property("hidden")), None)

            def piece(unit, tag):
                mesh, = [p for p in unit.get_components_by_class(ue.StaticMeshComponent) if p.component_has_tag(tag)]
                return mesh

            def state(pc):
                ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.ReadColossi", pc)
                return ue.SystemLibrary.get_console_variable_int_value("Realm.ColossusState")

            guards = [find(pc, "ARC_U14_Mesh") for pc in (guest, host)]
            titans = [find(pc, "ARC_U15_Mesh") for pc in (guest, host)]
            own, other = state(guest), state(host)
            assert time.monotonic() - start_age < 19, (phase, own, other, guest.get_selection_message())
            assert not other & 240 and not ability_bar(host), (own, other)
            if phase >= 12:
                counts = [len(ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "ColossusRemnant"))
                          for pc in (guest, host)]
                if phase == 12:
                    if counts != [2, 2]:
                        return False
                    ue.log("GARDEN both seats see two collapsing stone units")
                    phase += 1
                    last = frames
                    return False
                if any(counts) or any(guards + titans):
                    return False
                assert not guest.get_selection_count() and not (own | other) & 1022
                ue.log("GARDEN PIE passed, both fields, private timers, deselection and cleanup")
                return True
            if not all(guards + titans) or not all(mask & 13 == 13 for mask in (own, other)):
                return False

            def spread(titan):
                return (piece(titan, "ColossusCrownA").get_editor_property("relative_location").y
                        - piece(titan, "ColossusCrownB").get_editor_property("relative_location").y)

            if phase == 6:
                select(guards[0].get_actor_location())
            elif phase == 7:
                if "守律" not in ability_bar(guest):
                    return False
                ue.SystemLibrary.execute_console_command(guest.get_world(), "Realm.CastColossusField ARC_A14", guest)
            elif phase == 8:
                if own & 928 != 928 or other & 768 != 768:
                    return False
                ue.log(f"GARDEN both seats see protection while timers stay private {own} {other}")
                select(titans[0].get_actor_location())
            elif phase == 9:
                if "重构领域" not in ability_bar(guest):
                    return False
                ue.SystemLibrary.execute_console_command(guest.get_world(), "Realm.CastColossusField ARC_A15", guest)
            elif phase == 10:
                if not (own & 82 == 82 and other & 2):
                    return False
                if not all(spread(unit) > 120 for unit in titans):
                    return False
                if not all(abs(piece(unit, "ColossusShield").get_editor_property("relative_rotation").yaw) < 2 for unit in guards):
                    return False
                ue.log(f"GARDEN both pairs of crowns open, harvester slowed {own} {other}")
            elif phase == 11:
                if (own | other) & 818 or any(spread(unit) > 1 for unit in titans):
                    return False
                assert own == 205 and other == 13, (own, other)
                ue.log(f"GARDEN both fields clear before owner cooldowns {own} {other}")
                ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.FinishColossi", host)
    elif archmage_test:
        center = ue.Vector(-100, -11400, 0)
        if phase == 5:
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestArchmages", host)
            for pc in (guest, host):
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
        else:
            def find(pc, tag):
                return next((u for u in ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), tag)
                             if (u.get_actor_location() - center).length() < 1350 and not u.get_editor_property("hidden")), None)

            def piece(unit, tag):
                mesh, = [p for p in unit.get_components_by_class(ue.StaticMeshComponent) if p.component_has_tag(tag)]
                return mesh

            def state(pc):
                ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.ReadArchmages", pc)
                return ue.SystemLibrary.get_console_variable_int_value("Realm.ArchmageState")

            pair = [find(pc, "ARC_U12_Mesh") for pc in (guest, host)]
            masters = [find(pc, "ARC_U13_Mesh") for pc in (guest, host)]
            own, other = state(guest), state(host)
            assert time.monotonic() - start_age < 9, (phase, own, other, pair, masters, guest.get_selection_message())
            if not all(pair + masters) or not own & 256 or not other & 256:
                return False
            assert not other & 1536 and not ability_bar(host)
            assert not piece(pair[1], "ScholarExit").is_visible()
            if phase == 6:
                original = pair[0].get_actor_location()
                select(original)
            elif phase == 7:
                if "折叠空间" not in ability_bar(guest):
                    return False
                assert guest.cast_element_at(screen(original + ue.Vector(0, 950, 0)))
            elif phase == 8:
                if not own & 512 or not piece(pair[0], "ScholarExit").is_visible():
                    return False
                if (pair[0].get_actor_location() - pair[1].get_actor_location()).length() > 2:
                    return False
                distance = (pair[0].get_actor_location() - original).length()
                requested = screen(original + ue.Vector(0, 950, 0))
                landed = screen(pair[0].get_actor_location())
                error_px = ((landed.x - requested.x)**2 + (landed.y - requested.y)**2)**.5
                assert 0 < distance <= 1200 and error_px <= 1.5, (distance, error_px)
                ue.log(f"GARDEN archmage blink {distance:.1f} cm, error {error_px:.2f} px, both positions agree, owner endpoints only")
                select(masters[0].get_actor_location())
            elif phase == 9:
                if "元素禁锢" not in ability_bar(guest):
                    return False
                assert guest.cast_element_at(screen(center + ue.Vector(350, 850, 0)))
            elif phase == 10:
                if not (own & 255 and other & 255 and own & 1024):
                    return False
                if piece(masters[0], "ScholarStaff").get_editor_property("relative_rotation").pitch > -27:
                    return False
                assert abs((own & 255) - (other & 255)) <= 3, (own, other)
                assert piece(masters[1], "ScholarStaff").get_editor_property("relative_rotation").pitch > -25
                ue.log(f"GARDEN visible bind steps guest={own & 255} host={other & 255}, private spell posture")
            elif phase == 11:
                if own & 255 or other & 255:
                    return False
                assert own == 1792 and other == 256, (own, other)
                assert not piece(pair[0], "ScholarExit").is_visible()
                ue.log("GARDEN PIE passed, both seats clear bind, private cooldowns and blink endpoints")
                return True
    elif aerie_test:
        center = ue.Vector(-100, -11400, 1200)

        def state(pc):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.ReadAerie", pc)
            return ue.SystemLibrary.get_console_variable_int_value("Realm.AerieState")

        def flyer(pc, tag):
            actors = ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)
            return next((u for u in actors if u.actor_has_tag(tag)
                         and (u.get_actor_location() - center).length() < 800), None)

        def trails(unit):
            return sum(m.is_visible() for m in unit.get_components_by_class(ue.StaticMeshComponent)
                       if m.component_has_tag("AerieTrail"))

        if phase == 5:
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestAerie", host)
            for pc in (host, guest):
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            start_age = time.monotonic()
        else:
            pcs = [guest, host]
            wyverns = [flyer(pc, "ARC_U11_Mesh") for pc in pcs]
            griffins = [flyer(pc, "ARC_U10_Mesh") for pc in pcs]
            flags = [state(pc) for pc in pcs]
            assert time.monotonic() - start_age < 9, (phase, flags, guest.get_selection_message())
            assert not flags[1] & 2, flags
            if phase >= 11:
                remains = [[a for a in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.Actor)
                            if a.actor_has_tag("AerieRemnant")] for pc in pcs]
                if phase == 11:
                    counts = [len(items) for items in remains]
                    if original != counts:
                        ue.log(f"GARDEN falling counts guest and host {counts} states {flags}")
                        original = counts
                    if not all(len(items) == 2 for items in remains):
                        return False
                    ue.log("GARDEN both seats observe both falling creatures")
                    phase += 1
                    last = frames
                    return False
                if any(remains) or any(griffins + wyverns):
                    return False
                assert flags == [0, 0] and not guest.get_selection_count()
                ue.log("GARDEN PIE passed, both seats clear fallen flyers and effects")
                return True
            if not all(griffins + wyverns) or not all(mask & 1 for mask in flags):
                return False
            if phase == 6:
                if not all(mask & 8 for mask in flags):
                    return False
                ue.log(f"GARDEN both seats see gust slow {flags}")
                select(wyverns[0].get_actor_location())
            elif phase == 7:
                if "龙息" not in guest.get_selection_message():
                    return False
                assert guest.cast_element_at(screen(ue.Vector(445, -10850, 0)))
            elif phase == 8:
                if not all(mask & 4 for mask in flags):
                    return False
                assert flags[0] & 2
                ue.log(f"GARDEN cast visible to both, private cooldown {flags}")
            elif phase == 9:
                if not all(trails(u) == 5 for u in wyverns):
                    return False
                for unit in wyverns:
                    body, = [p for p in unit.get_components_by_class(ue.StaticMeshComponent)
                             if p.component_has_tag("AerieBody")]
                    assert abs(body.get_world_rotation().yaw - 90) < 3, body.get_world_rotation()
                ue.log("GARDEN both views show one northward sweep")
            elif phase == 10:
                if any(mask & 12 for mask in flags) or any(trails(u) for u in wyverns):
                    return False
                assert flags == [3, 1], flags
                ue.log("GARDEN both views clear wind slow and fire, guest cooldown only")
                ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.FinishAerie", host)
    elif specialist_test:
        center = ue.Vector(-100, -11400, 0)
        if phase == 5:
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestSpecialists", host)
            for pc in (host, guest):
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
        else:
            def find_pair(pc):
                actors = ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)
                return [next((u for u in actors if u.actor_has_tag(tag) and (u.get_actor_location() - center).length() < 950), None)
                        for tag in ("ARC_U07_Mesh", "ARC_U09_Mesh")]

            def piece(actor, tag):
                mesh, = [m for m in actor.get_components_by_class(ue.StaticMeshComponent) if m.component_has_tag(tag)]
                return mesh

            def walker_health(pc):
                ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.ObserveWalker", pc)
                return ue.SystemLibrary.get_console_variable_int_value("Realm.SpecialistHP")

            walker, medic = find_pair(guest)
            seen, observer = find_pair(host)
            if not all((walker, medic, seen, observer)):
                return False
            assert not seen.get_editor_property("hidden") and not observer.get_editor_property("hidden")
            assert not piece(observer, "SpecialistLink").is_visible()
            assert piece(observer, "SpecialistSpine").get_editor_property("relative_location").z < 34
            if phase == 6:
                original = walker.get_actor_location()
                select(original)
            elif phase == 7:
                assert "闪电步" in guest.get_selection_message(), guest.get_selection_message()
                before = [walker_health(pc) for pc in (guest, host)]
                assert before == [189, 189], before
                assert guest.cast_element_at(screen(original + ue.Vector(0, 470, 0)))
                start_age = time.monotonic()
            elif phase == 8:
                if piece(walker, "SpecialistBladeR").get_editor_property("relative_location").x > 30:
                    assert time.monotonic() - start_age < 4, guest.get_selection_message()
                    return False
                assert piece(seen, "SpecialistBladeR").get_editor_property("relative_location").x > 40
                ue.log("GARDEN specialist guest dash posture")
            elif phase == 9:
                if (walker.get_actor_location() - seen.get_actor_location()).length() > 2:
                    return False
                distance = (walker.get_actor_location() - original).length()
                assert abs(distance - 470) < 12, distance
                select(medic.get_actor_location())
                ue.log(f"GARDEN specialist synchronized dash {distance:.1f} cm")
            elif phase == 10:
                guest.command_at(screen(walker.get_actor_location()), False, False)
                start_age = time.monotonic()
            elif phase == 11:
                if not piece(medic, "SpecialistLink").is_visible():
                    assert time.monotonic() - start_age < 4, (guest.get_selection_message(),
                        piece(medic, "SpecialistSpine").get_editor_property("relative_location").z,
                        walker.get_editor_property("hidden"), walker_health(guest))
                    return False
                assert "持续治疗中" in guest.get_selection_message()
                ue.log("GARDEN specialist private healing link")
            elif phase == 12:
                if piece(medic, "SpecialistLink").is_visible() or time.monotonic() - start_age < 5.3:
                    return False
                assert "右键 9 米" in guest.get_selection_message()
                select(walker.get_actor_location())
            elif phase == 13:
                assert "闪电步" in guest.get_selection_message(), guest.get_selection_message()
                after = [walker_health(pc) for pc in (guest, host)]
                assert after == [279, 279], after
                ue.log("GARDEN PIE passed, specialist dash, both views 189 to 279 and owner-only tether cleared")
                return True
    elif scholar_test:
        center = ue.Vector(-100, -11400, 0)
        if phase == 5:
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestScholars", host)
            for pc in (host, guest):
                ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 3.0)
        elif phase == 6:
            if guest.observed_elements() < 15:
                return False
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
        else:
            index, action = divmod(phase - 7, 3)
            tag = f"ARC_U0{index + 3}_Mesh"

            def scholar(pc):
                unit, = [u for u in ue.GameplayStatics.get_all_actors_of_class(pc.get_world(), ue.RealmUnit)
                         if u.actor_has_tag(tag) and (u.get_actor_location() - center).length() < 900]
                assert not unit.get_editor_property("hidden")
                return unit

            def cast_pose(unit):
                label = "ScholarPalmL" if index == 0 else "ScholarStaff"
                piece, = [m for m in unit.get_components_by_class(ue.StaticMeshComponent) if m.component_has_tag(label)]
                if index == 1:
                    return abs(piece.get_editor_property("relative_rotation").yaw) > 14
                return piece.get_editor_property("relative_location").z > (53 if index == 0 else 31)

            owner, observer = scholar(guest), scholar(host)
            assert not cast_pose(observer) and not ability_bar(host)
            if action == 0:
                select(owner.get_actor_location())
            elif action == 1:
                if frames - last < 12:
                    return False
                assert ("雨幕", "寒霜刻印", "引雷")[index] in ability_bar(guest), ability_bar(guest)
                assert guest.cast_element_at(screen(center + ue.Vector(0, 720, 0)))
                start_age = time.monotonic()
            else:
                if not cast_pose(owner):
                    assert time.monotonic() - start_age < 5, (tag, guest.get_selection_message())
                    return False
                ue.log(f"GARDEN scholar {tag} guest gesture, host sees unit without private gesture")
                if index == 2:
                    ue.log("GARDEN PIE passed, three Arcane gestures and element privacy")
                    return True
    elif relay_test:
        if phase == 5:
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestQuantumWorks", host)
        else:
            site = next((b for b in buildings if b.actor_has_tag("FED_B12_Mesh")), None)
            if not site:
                return False
            center = site.get_actor_location()
            server = next(b for b in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmBuilding)
                          if (b.get_actor_location() - center).length() < 1)

            def tilt(actor):
                panels = [m.get_editor_property("relative_rotation").pitch
                          for m in actor.get_components_by_class(ue.StaticMeshComponent) if m.component_has_tag("RelayPetal")]
                assert len(panels) == 6 and max(panels) - min(panels) < .1, panels
                return panels[0]

            if phase == 6:
                for pc in (guest, host):
                    ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            elif phase == 7:
                select(center)
            else:
                assert not server.get_editor_property("hidden") and abs(tilt(server)) < 3.1, tilt(server)
                if phase == 8:
                    message = guest.get_selection_message()
                    assert "轨道天基打击" in message and "充能剩余" in message, message
                    ue.log("GARDEN relay " + message)
                    ue.GameplayStatics.set_global_time_dilation(host.get_world(), 5.0)
                elif phase == 9:
                    if "已就绪" not in guest.get_selection_message() or tilt(site) < 21.9:
                        return False
                    ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
                    assert host.observed_areas() == guest.observed_areas() == 0
                    ue.log(f"GARDEN relay ready guest={tilt(site)} host={tilt(server)}")
                    assert guest.cast_element_at(screen(center))
                elif phase == 10:
                    if host.observed_areas() != 1 or guest.observed_areas() != 1 or abs(tilt(site)) > 3.1:
                        return False
                    assert "充能剩余" in guest.get_selection_message()
                    assert "敌方预警 8 秒" in ability_bar(guest) and not ability_bar(host)
                    ue.log(f"GARDEN relay public warning, reset guest={tilt(site)} host={tilt(server)}")
                elif phase == 11:
                    if host.observed_areas() or guest.observed_areas():
                        return False
                    ue.log("GARDEN PIE passed, relay charge private and public warning cleared")
                    return True
    elif quantum_test:
        if phase == 5:
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestQuantumWorks", host)
        else:
            site = next((b for b in buildings if b.actor_has_tag("FED_B11_Mesh")), None)
            if not site:
                return False
            center = site.get_actor_location()
            server = next(b for b in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmBuilding)
                          if (b.get_actor_location() - center).length() < 1)

            def panel(actor, tag):
                mesh, = [m for m in actor.get_components_by_class(ue.StaticMeshComponent) if m.component_has_tag(tag)]
                return mesh.get_editor_property("relative_scale3d").x

            def doors(actor):
                return panel(actor, "QuantumGateL"), panel(actor, "QuantumRoofL")

            if phase == 6:
                for pc in (guest, host):
                    ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(center)
            elif phase == 7:
                select(center)
            elif phase == 8:
                assert not server.get_editor_property("hidden")
                click("FED_U13")
                ue.GameplayStatics.set_global_time_dilation(host.get_world(), 3.0)
            else:
                ground = next((u for u in units if u.actor_has_tag("FED_U13_Mesh")), None)
                carrier = next((u for u in units if u.actor_has_tag("FED_U15_Mesh")), None)
                gate, roof = doors(site)
                assert not server.get_editor_property("hidden") and min(doors(server)) > .99, doors(server)
                if phase == 9:
                    assert not ground and roof > .99
                    if gate > .06:
                        return False
                    ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
                    ue.log(f"GARDEN quantum ground guest={doors(site)} observer={doors(server)}")
                elif phase == 10:
                    if not ground:
                        return False
                    assert gate < .05
                    body, = [m for m in ground.get_components_by_class(ue.StaticMeshComponent) if m.component_has_tag("JammerBody")]
                    assert (body.get_world_location() - center).y < 620
                elif phase == 11:
                    if gate < .99:
                        return False
                    click("FED_U15")
                    ue.GameplayStatics.set_global_time_dilation(host.get_world(), 3.0)
                elif phase == 12:
                    assert not carrier and gate > .99
                    if roof > .06:
                        return False
                    ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
                    ue.log(f"GARDEN quantum air guest={doors(site)} observer={doors(server)}")
                elif phase == 13:
                    if not carrier:
                        return False
                    deck, = [m for m in carrier.get_components_by_class(ue.StaticMeshComponent)
                             if m.component_has_tag("CarrierDeck")]
                    assert roof < .05 and 675 < (deck.get_world_location() - center).z < 950
                elif phase == 14:
                    if roof < .99:
                        return False
                    assert carrier and ground
                    assert (carrier.get_actor_location() - ground.get_actor_location() - ue.Vector(0, 0, 1200)).length() < 1
                    ue.log("GARDEN PIE passed, guest deployed jammer and carrier while visible enemy doors stayed closed")
                    return True
    elif puppet_test or pack_test or cart_test:
        workers = [u for u in units if u.actor_has_tag(guest_civ + "_U01_Mesh")]
        if len(workers) != 2:
            return False
        worker = min(workers, key=lambda u: u.get_actor_location().x) if phase == 5 else next(
            u for u in workers if u.get_name() == soldier_name)
        if phase == 5:
            soldier_name = worker.get_name()
            home = worker.get_actor_location()
            select(home)
            server_workers = [u for u in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmUnit)
                              if u.actor_has_tag(guest_civ + "_U01_Mesh")]
            original = next(u for u in server_workers if (u.get_actor_location() - home).length() < 1)
            mines = ue.GameplayStatics.get_all_actors_of_class(guest.get_world(), ue.RealmDeposit)
            mine = min(mines, key=lambda m: (m.get_actor_location() - home).length())
            guest.command_at(screen(mine.get_actor_location()), False, False)
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif cart_test:
            def casket(unit):
                meshes = unit.get_components_by_class(ue.StaticMeshComponent)
                def part(name):
                    mesh, = [m for m in meshes if m.component_has_tag("SoulCart" + name)]
                    return mesh
                return (part("Cargo").is_visible(), part("Lid").get_editor_property("relative_rotation").pitch,
                        part("Chest").get_editor_property("relative_rotation").pitch,
                        part("Lock").get_editor_property("relative_rotation").pitch)

            loaded, lid, tilt, latch = casket(worker)
            host_load, host_lid, host_tilt, host_latch = casket(original)
            assert not host_load and abs(host_lid) < 1 and abs(host_tilt) < 1 and host_latch < -60, casket(original)
            card = ability_bar(guest)
            age = ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age
            assert age < 24, (phase, age, card, casket(worker))
            if phase == 6:
                if not loaded or lid < 55:
                    return False
                assert "本趟 0 庭晶" in card, card
            elif phase == 7:
                if "本趟 100 庭晶" not in card:
                    return False
                assert loaded and abs(latch) < 1 and abs(lid) < 1, casket(worker)
            elif phase == 8:
                if tilt > -35:
                    return False
                assert "本趟 100 庭晶" in card and latch < -60 and lid > 55, card
            elif phase == 9:
                if loaded or "本趟 0 庭晶" not in card:
                    return False
                assert abs(tilt) < 1 and abs(lid) < 1 and latch < -60
                ue.log("GARDEN PIE passed, guest soul cart delivery and host privacy")
                return True
            ue.log(f"GARDEN SoulCart phase {phase} age={age:.2f} lid={lid:.1f} chest={tilt:.1f} lock={latch:.1f}")
        elif pack_test:
            def panniers(unit):
                meshes = unit.get_components_by_class(ue.StaticMeshComponent)
                cargo = [m for m in meshes if m.component_has_tag("PackTrainCargo")]
                buckles = [m for m in meshes if m.component_has_tag("PackTrainBuckle")]
                assert len(cargo) == len(buckles) == 2
                cargo.sort(key=lambda m: m.get_attach_parent().get_editor_property("relative_location").y)
                return (cargo[0].is_visible(), cargo[1].is_visible(),
                        max(abs(m.get_editor_property("relative_rotation").roll) for m in buckles))

            left, right, angle = panniers(worker)
            assert panniers(original) == (False, False, 0), panniers(original)
            card = ability_bar(guest)
            age = ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age
            assert age < 24, (phase, age, card, panniers(worker))
            if phase == 6:
                if not left or right:
                    return False
                assert "本趟 0 庭晶" in card, card
            elif phase == 7:
                if "本趟 100 庭晶" not in card:
                    return False
                assert left and right and angle < 1
            elif phase == 8:
                if angle < 70:
                    return False
                assert "本趟 100 庭晶" in card, card
            elif phase == 9:
                if left or right or "本趟 0 庭晶" not in card:
                    return False
                assert angle < 1
                ue.log("GARDEN PIE passed, guest pack train delivery and host privacy")
                return True
            ue.log(f"GARDEN PackTrain phase {phase} age={age:.2f} bags={left},{right} clasp={angle:.1f}")
        else:
            def pose(unit):
                meshes = unit.get_components_by_class(ue.StaticMeshComponent)
                cargo, = [m for m in meshes if m.component_has_tag("PuppetCargo")]
                body, = [m for m in meshes if m.component_has_tag("PuppetBody")]
                basket, = [m for m in meshes if m.component_has_tag("PuppetBasket")]
                arms = [m for m in meshes if m.component_has_tag("PuppetArm")]
                assert len(arms) == 2
                return (cargo.is_visible(), body.get_editor_property("relative_rotation").pitch,
                        basket.get_editor_property("relative_rotation").pitch,
                        min(m.get_editor_property("relative_rotation").pitch for m in arms))

            remote, lean, tip, raised = pose(original)
            assert not remote and abs(lean) < 1 and abs(tip) < 1 and raised < 35, pose(original)
            visible, lean, tip, raised = pose(worker)
            card = ability_bar(guest)
            age = ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age
            assert age < 24, (phase, age, card, pose(worker))
            if phase == 6:
                if raised < 60 or not visible:
                    return False
                assert "本趟 0 庭晶" in card, card
            elif phase == 7:
                if "本趟 100 庭晶" not in card:
                    return False
                assert visible and lean < -12 and abs(tip) < 1
            elif phase == 8:
                if tip < 60:
                    return False
                assert visible and "本趟 100 庭晶" in card and lean < -25, card
            elif phase == 9:
                if visible or "本趟 0 庭晶" not in card:
                    return False
                assert abs(tip) < 1 and abs(lean) < 1
                ue.log("GARDEN PIE passed, guest puppet delivery and host privacy")
                return True
            ue.log(f"GARDEN puppet phase {phase} age={age:.2f} lean={lean:.1f} basket={tip:.1f} arms={raised:.1f}")
    elif collector_test:
        workers = [u for u in units if u.actor_has_tag("ARC_U01_Mesh")]
        if len(workers) != 2:
            return False
        worker = min(workers, key=lambda u: u.get_actor_location().x) if phase == 5 else next(
            u for u in workers if u.get_name() == soldier_name)
        if phase == 5:
            soldier_name = worker.get_name()
            home = worker.get_actor_location()
            select(home)
            server_workers = [u for u in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmUnit)
                              if u.actor_has_tag("ARC_U01_Mesh")]
            original = next(u for u in server_workers if (u.get_actor_location() - home).length() < 1)
            mines = ue.GameplayStatics.get_all_actors_of_class(guest.get_world(), ue.RealmDeposit)
            mine = min(mines, key=lambda m: (m.get_actor_location() - home).length())
            guest.command_at(screen(mine.get_actor_location()), False, False)
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        else:
            def pose(unit):
                meshes = unit.get_components_by_class(ue.StaticMeshComponent)
                cargo, = [m for m in meshes if m.component_has_tag("CollectorCargo")]
                arcs = [m for m in meshes if m.component_has_tag("CollectorArc")]
                leaves = [m for m in meshes if m.component_has_tag("CollectorCase")]
                assert len(arcs) == 6 and len(leaves) == 3
                return (cargo.is_visible(), min(m.get_editor_property("relative_location").z for m in arcs),
                        min(m.get_editor_property("relative_location").length() for m in leaves))

            assert pose(original) == (False, 133.0, 102.0), pose(original)
            visible, height, radius = pose(worker)
            card = ability_bar(guest)
            age = ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age
            assert age < 22, (phase, age, card)
            if phase == 6:
                if height < 170 or not visible:
                    return False
                assert "本趟 0 庭晶" in card, card
            elif phase == 7:
                if "本趟 100 庭晶" not in card:
                    return False
                assert visible and height == 133
            elif phase == 8:
                if radius < 106:
                    return False
                assert visible and "本趟 100 庭晶" in card, card
            elif phase == 9:
                if visible or "本趟 0 庭晶" not in card:
                    return False
                assert abs(radius - 102) < .1
                ue.log("GARDEN PIE passed, guest collector delivery and host privacy")
                return True
            ue.log(f"GARDEN collector phase {phase} age={age:.2f} arc={height:.1f} case={radius:.1f}")
    elif sanctum_test or mountain_test or court_test:
        prefix = "NightCourt" if court_test else "MountainGate" if mountain_test else "Sanctum"
        scout = "WraithScout" if court_test else "Disciple" if mountain_test else "Familiar"
        sanctum = next((b for b in buildings if b.actor_has_tag(guest_civ + "_B01_Mesh")), None)
        if not sanctum:
            return False
        home = sanctum.get_actor_location()
        server = next(b for b in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmBuilding)
                      if (b.get_actor_location() - home).length() < 1)

        def gate(site):
            meshes = site.get_components_by_class(ue.StaticMeshComponent)
            preview, = [m for m in meshes if m.component_has_tag(prefix + scout)]
            doors = [abs(m.get_editor_property("relative_location").y)
                    for m in meshes if m.component_has_tag(prefix + "Door")]
            assert len(doors) == 2
            lights = sum(m.is_visible() for m in meshes if m.component_has_tag("SanctumStep"))
            return preview, doors, lights

        remote, closed, hidden_lights = gate(server)
        assert not remote.is_visible() and max(closed) < 60 and not hidden_lights, "Private launch visible on host"
        pet, offsets, lit = gate(sanctum)
        familiars = [u for u in units if u.actor_has_tag(guest_civ + "_U02_Mesh")]
        if phase == 5:
            original = {u.get_name() for u in familiars}
            assert not pet.is_visible() and max(offsets) < 60 and not lit
            select(home)
        elif phase == 6:
            click(guest_civ + "_U02")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 7:
            if not pet.is_visible() or min(offsets) < 170 or (sanctum_test and lit != 6):
                return False
            assert all(u.get_name() in original for u in familiars)
            ue.log(f"GARDEN {prefix} doors {offsets}")
        elif phase == 8:
            if not pet.is_visible() or pet.get_editor_property("relative_location").x <= 500:
                return False
            ue.log(f"GARDEN {prefix} sliding {pet.get_editor_property('relative_location')}")
        elif phase == 9:
            new = [u for u in familiars if u.get_name() not in original]
            if not new:
                return False
            elapsed = ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age
            assert 7.9 <= elapsed < 9 and not pet.is_visible() and len(new) == 1, elapsed
            assert (new[0].get_actor_location() - home - ue.Vector(0, -850, 0)).length() < 1
            body = next(m for m in new[0].get_components_by_class(ue.StaticMeshComponent)
                        if m.component_has_tag(scout + "Body"))
            assert abs(body.get_world_rotation().yaw + 90) < 1
            select(new[0].get_actor_location())
            ue.log(f"GARDEN {prefix} {scout} after {elapsed:.2f}s " + guest.get_selection_message())
        elif phase == 10:
            if max(offsets) > 60 or lit:
                return False
            assert not pet.is_visible() and guest.get_selection_count() == 1
            ue.log("GARDEN PIE passed, guest court launch and host privacy" if court_test else
                   "GARDEN PIE passed, guest mountain launch and host privacy" if mountain_test else
                   "GARDEN PIE passed, guest sanctum launch and host privacy")
            return True
    elif lab_test or sentry_test or tier_two_site:
        def find_site(kind):
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestGuestSite " + kind, host)
            x = ue.SystemLibrary.get_console_variable_int_value("Realm.GuestSiteX")
            y = ue.SystemLibrary.get_console_variable_int_value("Realm.GuestSiteY")
            assert x != -1 and y != -1, (kind, x, y)
            return ue.Vector(x, y, 0)

        def place(kind, point=None):
            point = point if point is not None else find_site(kind)
            click(kind)
            assert guest.confirm_building(screen(point)), (kind, point)
            ue.log(f"GARDEN guest build {kind} at {point}")

        if outpost_test and phase >= 11:
            if phase == 11:
                if not any(u.actor_has_tag("FED_U02_Mesh") and (u.get_actor_location() - original).length() < 1000
                           for u in units):
                    return False
                place("FED_B10", original)
            else:
                site = next((b for b in buildings if b.actor_has_tag("FED_B10_Mesh")), None)
                if not site:
                    return False
                center = site.get_actor_location()
                assert (center - original).length() < 1
                server = next(b for b in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmBuilding)
                              if (b.get_actor_location() - center).length() < 1)

                def outpost_part(actor, tag):
                    mesh, = [m for m in actor.get_components_by_class(ue.StaticMeshComponent) if m.component_has_tag(tag)]
                    return mesh

                if phase == 12:
                    ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
                    select(center)
                    ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestOutpostContact 1200", host)
                    # A worker sees only 11 m. Let a second worker observe the enemy site independently.
                    spotter = next(u for u in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmUnit)
                                   if u.actor_has_tag("NGT_U01_Mesh") and (u.get_actor_location() - center).length() > 1300)
                    spotter.set_actor_location(center + ue.Vector(0, -800, 0), False, True)
                    start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
                else:
                    if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < (2.2 if phase == 13 else 1):
                        return False
                    for actor, owner in ((server, False), (site, True)):
                        assert not actor.get_editor_property("hidden"), owner
                        assert outpost_part(actor, "OutpostBoundary").is_visible() == owner, owner
                        assert outpost_part(actor, "OutpostMast").get_editor_property("relative_scale3d").z > .99
                    contacts = [u for u in units if u.actor_has_tag("NGT_U01_Mesh")
                                and (u.get_actor_location() - center - ue.Vector(1200, 0, 0)).length() < 10]
                    assert any(u.actor_has_tag("NGT_U01_Mesh") and (u.get_actor_location() - center).length() < 810
                               for u in units)
                    if phase == 13:
                        assert len(contacts) == 1 and abs((contacts[0].get_actor_location() - center).length() - 1200) < .5
                        ue.log("GARDEN outpost owner boundary only, guest detected worker at 1200 cm")
                        ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestOutpostContact 1201", host)
                        start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
                    else:
                        assert not contacts
                        assert any(u.actor_has_tag("NGT_U01_Mesh") and abs((u.get_actor_location() - center).length() - 1201) < .5
                                   for u in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmUnit))
                        ue.log("GARDEN PIE passed, guest lost concealed host worker at 1201 cm")
                        return True
        elif skyshield_test and phase >= 11:
            if phase == 11:
                place("FED_B09")
            else:
                battery = next((b for b in buildings if b.actor_has_tag("FED_B09_Mesh")), None)
                if not battery:
                    return False
                center = battery.get_actor_location()
                server = next(b for b in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmBuilding)
                              if (b.get_actor_location() - center).length() < 1)
                if phase == 12:
                    ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
                    select(center)
                    start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
                elif phase == 13:
                    if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 1.5:
                        return False
                    original = {"host": [], "guest": []}
                    ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestHostAircraft", host)
                    start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
                else:
                    for side, site in (("host", server), ("guest", battery)):
                        bolt, = [m for m in site.get_components_by_class(ue.StaticMeshComponent)
                                 if m.component_has_tag("SkyShieldBolt")]
                        if not site.get_editor_property("hidden") and bolt.is_visible():
                            offset = bolt.get_world_location() - center
                            if abs(offset.x) > 40:
                                rack = "L" if offset.x > 0 else "R"
                                if not original[side] or original[side][-1] != rack:
                                    assert offset.y > 50 and offset.z > 215, (side, offset)
                                    original[side].append(rack)
                                    ue.log(f"GARDEN SkyShield {side} {rack} {offset}")
                    if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age > 4:
                        raise AssertionError(original)
                    if min(map(len, original.values())) < 3:
                        return False
                    assert original["host"] == original["guest"] == ["L", "R", "L"], original
                    ue.log("GARDEN PIE passed, host and guest saw alternating SkyShield volleys")
                    return True
        elif tier_two_site and phase >= 8:
            if phase == 8:
                lab = next((b for b in buildings if b.actor_has_tag("FED_B06_Mesh")), None)
                if not lab:
                    return False
                select(lab.get_actor_location())
            elif phase == 9:
                click("Age2")
                start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
            elif phase == 10:
                if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 65 or guest.observed_balance() < 950:
                    return False
                if outpost_test:
                    original = find_site("FED_B10")
                    ue.GameplayStatics.get_player_pawn(guest.get_world(), 0).focus_ground(original)
                    click("TabBase")
                elif skyshield_test:
                    click("TabDefense")
                else:
                    place("FED_B08")
            else:
                base = next((b for b in buildings if b.actor_has_tag("FED_B08_Mesh")), None)
                if not base or (phase == 11 and guest.observed_balance() < 720):
                    return False
                center = base.get_actor_location()
                server = next(b for b in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmBuilding)
                              if (b.get_actor_location() - center).length() < 1)

                def part(actor, tag):
                    mesh, = [m for m in actor.get_components_by_class(ue.StaticMeshComponent) if m.component_has_tag(tag)]
                    return mesh

                def roof(actor):
                    return part(actor, "AirbaseRoofL").get_editor_property("relative_scale3d").x

                assert roof(server) > .99
                if phase == 11:
                    ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
                    select(center)
                    miner = next(u for u in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmUnit)
                                 if u.actor_has_tag("NGT_U01_Mesh"))
                    miner.set_actor_location(center + ue.Vector(0, 750, 0), False, True)
                elif phase == 12:
                    if server.get_editor_property("hidden"):
                        return False
                    click("FED_U11")
                else:
                    assert not server.get_editor_property("hidden")
                    bomber = next((u for u in units if u.actor_has_tag("FED_U11_Mesh")), None)
                    if phase == 13:
                        assert not bomber
                        if roof(base) > .04:
                            return False
                        ue.log(f"GARDEN airbase roof guest {roof(base):.3f} host {roof(server):.3f}")
                    elif phase == 14:
                        if not bomber:
                            return False
                        body = part(bomber, "FlightBody")
                        altitude = body.get_world_location().z - center.z
                        assert altitude < 300 and roof(base) < .04, altitude
                        ue.log(f"GARDEN guest bomber launches at {altitude:.1f} cm")
                    elif phase == 15:
                        if roof(base) < .99:
                            return False
                        assert bomber and (part(bomber, "FlightBody").get_world_location() - bomber.get_actor_location()).length() < 1
                        ue.log("GARDEN PIE passed, guest bomber reached exit and visible enemy hangar stayed closed")
                        return True
        elif lab_test or tier_two_site:
            assert host.observed_studies() == 0
            if phase == 5:
                if len(buildings) != 2 or len(units) != 3:
                    return False
                if tier_two_site:
                    core = next(b for b in buildings if b.actor_has_tag("FED_B01_Mesh"))
                    mines = ue.GameplayStatics.get_all_actors_of_class(guest.get_world(), ue.RealmDeposit)
                    mine = min(mines, key=lambda m: (m.get_actor_location() - core.get_actor_location()).length())
                    for worker in units:
                        if worker.actor_has_tag("FED_U01_Mesh"):
                            select(worker.get_actor_location())
                            guest.command_at(screen(mine.get_actor_location()), False, False)
                ue.GameplayStatics.set_global_time_dilation(host.get_world(), 4.0)
                place("FED_B03")
            elif phase == 6:
                if not any(b.actor_has_tag("FED_B03_Mesh") for b in buildings):
                    return False
                place("FED_B04")
            elif phase == 7:
                if not any(b.actor_has_tag("FED_B04_Mesh") for b in buildings):
                    return False
                place("FED_B06")
            else:
                lab = next((b for b in buildings if b.actor_has_tag("FED_B06_Mesh")), None)
                if not lab:
                    return False
                center = lab.get_actor_location()
                server = next(b for b in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmBuilding)
                              if (b.get_actor_location() - center).length() < 1)

                def gauge(building):
                    mast, = [m for m in building.get_components_by_class(ue.StaticMeshComponent)
                             if m.component_has_tag("ResearchLabGauge")]
                    return mast.get_editor_property("relative_scale3d").z

                assert gauge(server) < .3
                if phase == 8:
                    ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
                    select(center)
                    # Keep the lab in enemy sight for the entire study.
                    miner = next(u for u in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmUnit)
                                 if u.actor_has_tag("NGT_U01_Mesh"))
                    miner.set_actor_location(center + ue.Vector(0, 750, 0), False, True)
                elif phase == 9:
                    if server.get_editor_property("hidden"):
                        return False
                    assert gauge(lab) < .3 and guest.observed_studies() == 0
                    click("FED_T01")
                elif phase == 10:
                    assert not server.get_editor_property("hidden")
                    if not guest.observed_studies():
                        assert gauge(lab) < .3
                        return False
                    if gauge(lab) < .97:
                        return False
                    assert guest.observed_studies() == 1
                    ue.log(f"GARDEN lab gauge guest {gauge(lab):.2f} host {gauge(server):.2f}")
                elif phase == 11:
                    assert not server.get_editor_property("hidden")
                    if gauge(lab) > .3:
                        return False
                    ue.log("GARDEN PIE passed, guest study complete and host in sight saw idle gauge")
                    return True
        elif phase == 5:
            if len(buildings) != 2 or len(units) != 3:
                return False
            place("FED_B03")
        elif phase == 6:
            if not any(b.actor_has_tag("FED_B03_Mesh") for b in buildings):
                return False
            click("TabDefense")
        elif phase == 7:
            place("FED_B05")
        else:
            sentry = next((b for b in buildings if b.actor_has_tag("FED_B05_Mesh")), None)
            if not sentry:
                return False
            center = sentry.get_actor_location()
            server = next(b for b in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmBuilding)
                          if (b.get_actor_location() - center).length() < 1)

            def gun(site):
                barrel, = [m for m in site.get_components_by_class(ue.StaticMeshComponent)
                           if m.component_has_tag("SentryBarrel")]
                return barrel.get_editor_property("relative_location").x, barrel.get_socket_location("Muzzle") - center

            if phase == 8:
                select(center)
                original = set()
                start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
            elif phase == 9:
                if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 1.5:
                    return False
                # Stage a real host miner in mutual sight, leaving the gun on auto guard.
                miner = next(u for u in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmUnit)
                             if u.actor_has_tag("NGT_U01_Mesh"))
                miner.set_actor_location(center + ue.Vector(0, 850, 0), False, True)
                start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
            elif phase == 10:
                for label, building in (("host", server), ("guest", sentry)):
                    slide, tip = gun(building)
                    if label not in original and slide < 42 and tip.y > 150 and abs(tip.x) < 3:
                        assert abs(tip.z - 169) < 1, (label, tip)
                        original.add(label)
                        ue.log(f"GARDEN sentry {label} recoil {slide:.1f} muzzle {tip}")
                if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age > 6:
                    raise AssertionError((original, gun(server), gun(sentry)))
                if len(original) != 2:
                    return False
            elif phase == 11:
                if min(gun(server)[0], gun(sentry)[0]) < 51:
                    return False
                assert guest.get_selection_count() == 1
                ue.log("GARDEN PIE passed, both players saw the sentry fire and recover")
                return True
    elif fusion_test:
        if phase == 5:
            core = next((b for b in buildings if b.actor_has_tag("FED_B01_Mesh")), None)
            if not core or len(units) != 3:
                return False
            home = core.get_actor_location()
            click("FED_B04")
            assert guest.confirm_building(screen(school_site("B04")))
        else:
            plant = next((b for b in buildings if b.actor_has_tag("FED_B04_Mesh")), None)
            if not plant:
                return False
            center = plant.get_actor_location()
            server = next(b for b in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmBuilding)
                          if (b.get_actor_location() - center).length() < 1)

            def relay(building):
                arm, = [m for m in building.get_components_by_class(ue.StaticMeshComponent)
                        if m.component_has_tag("FusionArm")]
                return arm.get_socket_location("Relay") - building.get_actor_location()

            remote = relay(server)
            assert remote.x > 260 and abs(remote.y) < 1, remote
            if phase == 6:
                click("FED_B03")
                assert guest.confirm_building(screen(school_site("B03")))
            else:
                load = next((b for b in buildings if b.actor_has_tag("FED_B03_Mesh")), None)
                if not load:
                    return False
                tip = relay(plant)
                if phase == 7:
                    assert tip.x > 260 and abs(tip.y) < 1, tip
                    select(center)
                elif phase == 8:
                    assert "电力调度" in ability_bar(guest)
                    guest.command_at(screen(load.get_actor_location()), False, False)
                    start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
                elif phase == 9:
                    elapsed = ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age
                    if elapsed < 1.5:
                        return False
                    assert "冷却剩余" in ability_bar(guest), ability_bar(guest)
                    assert tip.x < -260 and abs(tip.y) < 1, tip
                    ue.log(f"GARDEN fusion guest relay {tip}, host {remote}")
                    ue.log("GARDEN PIE passed, guest routes power and host sees idle relay")
                    return True
    elif barracks_test or yard_test or graveyard_test:
        if phase == 5:
            core = next((b for b in buildings if b.actor_has_tag(guest_civ + "_B01_Mesh")), None)
            if not core or len(units) != 3:
                return False
            home = core.get_actor_location()
            original = {u.get_name() for u in units}
            click(guest_civ + "_B03")
            position = school_site("B03")
            assert guest.confirm_building(screen(position))
            if graveyard_test:
                start_age = ue.GameplayStatics.get_time_seconds(guest.get_world())
                ue.log(f"GARDEN graveyard requested {position} from {home}")
        elif graveyard_test:
            def probe(action, pc=host):
                ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.NightGraveyardProbe " + action, pc)
                assert ue.SystemLibrary.get_console_variable_int_value("Realm.GraveyardResult") == 1, (phase, pc, action)

            def view(pc):
                probe("Read", pc)
                return tuple(ue.SystemLibrary.get_console_variable_int_value("Realm.Graveyard" + name) for name in ("HP", "Left"))

            def piece(actor, name):
                mesh, = [m for m in actor.get_components_by_class(ue.StaticMeshComponent) if m.component_has_tag("Graveyard" + name)]
                return mesh

            def pose(actor):
                doors = [piece(actor, "Door" + side).get_editor_property("relative_rotation").yaw for side in "LR"]
                return piece(actor, "Sigil").is_visible(), doors[0], doors[1]

            def closed(state):
                return not state[0] and max(abs(state[1]), abs(state[2])) < .5

            if phase == 6:
                site = next((b for b in buildings if b.actor_has_tag("NGT_B03_Mesh")), None)
                if not site:
                    assert ue.GameplayStatics.get_time_seconds(guest.get_world()) - start_age < 24, (
                        "Graveyard missing after construction", school_site("B03"), guest.observed_balance())
                    return False
                home = site.get_actor_location()
                probe("Observe")
                for pc in pcs:
                    ue.GameplayStatics.get_player_pawn(pc.get_world(), 0).focus_ground(home)
                start_age = ue.GameplayStatics.get_time_seconds(guest.get_world())
            else:
                own, remote = view(guest), view(host)
                assert ue.GameplayStatics.get_time_seconds(guest.get_world()) - start_age < 30, (phase, own, remote)
                assert remote[1] == -1
                if phase >= 15:
                    remains = [ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "GraveyardRemnant") for pc in pcs]
                    assert all(len(group) <= 1 for group in remains)
                    if phase == 15:
                        if not all(remains) or own[0] or remote[0]:
                            return False
                        fallen = []
                        for wreck, in remains:
                            assert (wreck.get_actor_location() - home).length() < 1
                            assert not any(piece(wreck, key).is_visible() for key in ("FlameL", "FlameR", "Sigil"))
                            walls = [piece(wreck, "Wall" + side).get_editor_property("relative_rotation").pitch for side in "LR"]
                            rows = [piece(wreck, "Row" + row).get_editor_property("relative_location").x for row in "ABC"]
                            if walls[0] > -54 or walls[1] < 54 or min(map(abs, rows)) < 5 or min(rows) * max(rows) >= 0:
                                return False
                            fallen.append((walls, rows))
                        ue.log(f"GARDEN graveyard inward walls and scattered stones in both views {fallen}")
                    else:
                        if any(remains):
                            return False
                        assert own == remote == (0, -1)
                        assert not any(b.actor_has_tag("NGT_B03_Mesh") for b in buildings)
                        ue.log("GARDEN PIE passed, night graveyard private training, open gates, visible damage and cleanup")
                        return True
                else:
                    site, = [b for b in buildings if b.actor_has_tag("NGT_B03_Mesh")]
                    server, = [b for b in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmBuilding)
                               if b.actor_has_tag("NGT_B03_Mesh") and (b.get_actor_location() - home).length() < 1]
                    if phase == 7 and (not remote[0] or server.get_editor_property("hidden")
                                       or not all(piece(b, "FlameL").is_visible() for b in (site, server))):
                        return False
                    assert not any(b.get_editor_property("hidden") for b in (site, server))
                    state, other = pose(site), pose(server)
                    assert closed(other), (phase, other)
                    if phase < 14:
                        assert own[0] == remote[0] == 1100, (phase, own, remote)
                    if phase == 7:
                        assert closed(state) and own[1] == -1
                        assert all((piece(b, "Base").get_socket_location("Exit") - home - ue.Vector(0, 550, 0)).length() < 1
                                   for b in (site, server))
                        select(home)
                    elif phase == 8:
                        click("NGT_U03")
                        start_age = ue.GameplayStatics.get_time_seconds(guest.get_world())
                    elif phase == 9:
                        if own[1] < 0 or not state[0]:
                            return False
                        assert own[1] > 36 and max(abs(state[1]), abs(state[2])) < .5
                        ue.log(f"GARDEN graveyard training owner {own} {state}, visible host {remote} {other}")
                    elif phase == 10:
                        assert state[0] and own[1] >= 0, (own, state)
                        if own[1] > 36:
                            assert max(abs(state[1]), abs(state[2])) < .5, (own, state)
                        if state[1] < 1:
                            return False
                        ue.log(f"GARDEN graveyard gate opening with {own[1]} steps left {state}")
                    elif phase == 11:
                        if abs(state[1] - 86) > .5 or abs(state[2] + 86) > .5:
                            return False
                        assert state[0] and 0 <= own[1] <= 36
                        ue.log(f"GARDEN graveyard open {state}, host {remote} {other}")
                    elif phase == 12:
                        recruits = [u for u in units if u.actor_has_tag("NGT_U03_Mesh") and u.get_name() not in original]
                        if not recruits or own[1] != -1:
                            return False
                        assert len(recruits) == 1 and (recruits[0].get_actor_location() - home - ue.Vector(0, 550, 0)).length() < 1
                        select(recruits[0].get_actor_location())
                        elapsed = ue.GameplayStatics.get_time_seconds(guest.get_world()) - start_age
                        ue.log(f"GARDEN graveyard NGT_U03 delivered at 550 cm after {elapsed:.2f}s")
                        start_age = ue.GameplayStatics.get_time_seconds(guest.get_world())
                    elif phase == 13:
                        if not closed(state):
                            return False
                        elapsed = ue.GameplayStatics.get_time_seconds(guest.get_world()) - start_age
                        assert elapsed <= .55 and own[1] == -1 and guest.get_selection_count() == 1, (elapsed, own)
                        ue.log(f"GARDEN graveyard sigil hidden, both gates closed after {elapsed:.2f}s")
                        probe("Hit")
                    elif phase == 14:
                        if own[0] != 600 or remote[0] != 600:
                            return False
                        shifts = [max(abs(piece(b, "Row" + row).get_editor_property("relative_location").x) for row in "ABC")
                                  for b in (site, server)]
                        if min(shifts) < 1:
                            return False
                        assert closed(state)
                        ue.log(f"GARDEN graveyard hit {own} {remote}, stone movement {shifts}")
                        probe("Destroy")
        else:
            site = next((b for b in buildings if b.actor_has_tag(guest_civ + "_B03_Mesh")), None)
            if not site:
                return False
            center = site.get_actor_location()
            server = next(b for b in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmBuilding)
                          if (b.get_actor_location() - center).length() < 1)

            def drill(building):
                meshes = building.get_components_by_class(ue.StaticMeshComponent)

                def pivot(part):
                    piece, = [m for m in meshes if m.component_has_tag(("Yard" if yard_test else "Barracks") + part)]
                    return piece.get_editor_property("relative_location")

                return -pivot("DoorL").x, pivot("DoorR").x, pivot("Swords" if yard_test else "Target").z

            left, right, target = drill(site)
            remote = drill(server)
            assert max(remote[:2]) < 80 and remote[2] < 100, remote
            if yard_test:
                def trainee(building):
                    marker, = [m for m in building.get_components_by_class(ue.StaticMeshComponent)
                               if m.component_has_tag("YardMarch")]
                    return marker

                assert not trainee(server).is_visible() and abs(remote[2] - 76) < .1, remote
            if phase == 6:
                select(center)
            elif phase == 7:
                click(guest_civ + "_U03")
                start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
            elif phase == 8:
                if target < (109 if yard_test else 210):
                    return False
                ue.log(f"GARDEN drill target {target:.1f}, host {remote}")
            elif phase == 9:
                if left < 125:
                    return False
                assert right < 82, (left, right)
                ue.log(f"GARDEN first door {left:.1f}, second {right:.1f}")
            elif phase == 10:
                if min(left, right) < 220:
                    return False
                if yard_test:
                    march = trainee(site)
                    if not march.is_visible():
                        return False
                    assert march.get_editor_property("static_mesh").get_name() == "TAI_U03_Mesh"
                    ue.log(f"GARDEN yard disciple exits gallery, host idle {remote}")
                ue.log(f"GARDEN both doors open, host {remote}")
            elif phase == 11:
                recruits = [u for u in units if u.actor_has_tag(guest_civ + "_U03_Mesh") and u.get_name() not in original]
                if not recruits:
                    return False
                assert len(recruits) == 1 and (recruits[0].get_actor_location() - center - ue.Vector(0, 550, 0)).length() < 1
                select(recruits[0].get_actor_location())
                elapsed = ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age
                ue.log(f"GARDEN barracks delivery at 550 cm after {elapsed:.2f}s")
            elif phase == 12:
                if max(left, right) > 80 or target > 100:
                    return False
                assert guest.get_selection_count() == 1
                if yard_test:
                    assert not trainee(site).is_visible() and abs(target - 76) < .1
                ue.log("GARDEN PIE passed, guest yard launch and host privacy" if yard_test else
                       "GARDEN PIE passed, guest barracks launch and host privacy")
                return True
    elif refinery_test or kiln_test or shed_test or furnace_test:
        def furnace_command(action, pc=host):
            ue.SystemLibrary.execute_console_command(pc.get_world(), "Realm.NightFurnaceProbe " + action, pc)
            assert ue.SystemLibrary.get_console_variable_int_value("Realm.FurnaceResult") == 1, (phase, action, pc)

        def furnace_view(pc):
            furnace_command("Read", pc)
            return tuple(ue.SystemLibrary.get_console_variable_int_value("Realm.Furnace" + name)
                         for name in ("HP", "Unload", "Job"))

        def furnace_part(actor, name):
            piece, = [m for m in actor.get_components_by_class(ue.StaticMeshComponent)
                      if m.component_has_tag("Furnace" + name)]
            return piece

        def furnace_pose(actor):
            tray = furnace_part(actor, "Tray").get_editor_property("relative_location")
            lift = furnace_part(actor, "Lift").get_editor_property("relative_location")
            lid = furnace_part(actor, "Lid").get_editor_property("relative_rotation").roll
            return furnace_part(actor, "Crystals").is_visible(), tray.x, tray.z, lift.x, lid

        def furnace_empty(pose):
            loaded, x, z, carriage, lid = pose
            return not loaded and abs(x) < 1 and abs(z - 126) < 1 and abs(carriage) < 1 and abs(lid) < 15

        if furnace_test and phase >= 13:
            pcs = (guest, host)
            remains = [ue.GameplayStatics.get_all_actors_with_tag(pc.get_world(), "FurnaceRemnant") for pc in pcs]
            views = [furnace_view(pc) for pc in pcs]
            assert all(len(group) <= 1 for group in remains), remains
            if phase == 13:
                if not all(remains) or any(view[0] for view in views):
                    return False
                angles = []
                for wreck, in remains:
                    assert (wreck.get_actor_location() - home).length() < 1
                    assert not furnace_part(wreck, "Crystals").is_visible() and not furnace_part(wreck, "Vent").is_visible()
                    angles.append(tuple(furnace_part(wreck, name).get_editor_property("relative_rotation").pitch
                                        for name in ("RailL", "RailR")))
                if not all(left * right < 0 and min(abs(left), abs(right)) > 10 for left, right in angles):
                    return False
                ue.log(f"GARDEN furnace broken rails on guest and host {angles}")
                phase += 1
                last = frames
                return False
            if any(remains):
                return False
            assert not any(view[0] for view in views) and not any(b.actor_has_tag("NGT_B02_Mesh") for b in buildings)
            ue.log("GARDEN PIE passed, night furnace transfer, private cargo and production, visible damage and cleanup")
            return True
        site = next((b for b in buildings if b.actor_has_tag(guest_civ + "_B02_Mesh")), None)
        if not site:
            return False
        home = site.get_actor_location()
        server = next(b for b in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmBuilding)
                      if (b.get_actor_location() - home).length() < 1)

        def shutter(building):
            door, = [m for m in building.get_components_by_class(ue.StaticMeshComponent)
                     if m.component_has_tag("FurnaceDoor" if furnace_test else "ShedDoor" if shed_test else
                                         "KilnDoor" if kiln_test else "RefineryGarage")]
            return door.get_editor_property("relative_scale3d").z

        if not furnace_test or phase >= 8:
            assert shutter(server) > .99, "Guest production visible at host refinery"
        workers = [u for u in units if u.actor_has_tag(guest_civ + "_U01_Mesh")]
        if furnace_test:
            if phase == 5:
                furnace_command("Observe")
                ue.GameplayStatics.get_player_pawn(host.get_world(), 0).focus_ground(home)
                start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
            else:
                own, remote = furnace_view(guest), furnace_view(host)
                pose, other = furnace_pose(site), furnace_pose(server)
                assert ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 65, (phase, own, remote, pose, other)
                if phase == 6 and (not remote[0] or server.get_editor_property("hidden")
                                   or furnace_part(server, "Frame").get_editor_property("relative_scale3d").z < .99):
                    return False
                assert not server.get_editor_property("hidden") and not site.get_editor_property("hidden")
                assert furnace_empty(other) and remote[1:] == (0, 0), (other, remote)
                if phase < 12:
                    assert own[0] == remote[0] == 1500, (own, remote)
                if phase == 6:
                    loaded, x, z, carriage, lid = pose
                    if not (loaded and x < -110 and z > 300 and carriage < -110 and lid < -40 and own[1]):
                        return False
                    dock = home + ue.Vector(0, 550, 0)
                    assert any((w.get_actor_location() - dock).length() < 1 for w in workers)
                    host_carts = ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmUnit)
                    cart, = [u for u in host_carts if u.actor_has_tag("NGT_U01_Mesh") and not u.get_editor_property("hidden")
                             and (u.get_actor_location() - dock).length() < 1]
                    cargo, = [m for m in cart.get_components_by_class(ue.StaticMeshComponent) if m.component_has_tag("SoulCartCargo")]
                    assert not cargo.is_visible(), "Cart load leaked to the observing seat"
                    ue.log(f"GARDEN furnace guest unloading 100 at 550 cm {own} {pose}, visible host {remote} {other}")
                elif phase == 7:
                    if own[1] or not furnace_empty(pose):
                        return False
                    ue.log(f"GARDEN furnace returned empty after transfer {pose}")
                elif phase == 9 and shutter(site) < .1:
                    assert own[2] == 1, own
                    ue.log(f"GARDEN furnace cart queue owner {own}, visible host {remote}")
                elif phase == 12:
                    if own[0] != 1000 or remote[0] != 1000:
                        return False
                    ue.log(f"GARDEN furnace nonlethal impact {own} {remote}")
                    furnace_command("Destroy")
        if kiln_test or shed_test or furnace_test:
            def charge(building):
                meshes = building.get_components_by_class(ue.StaticMeshComponent)
                crystals, = [m for m in meshes if m.component_has_tag("ShedSacks" if shed_test else "KilnCrystals")]
                lift, = [m for m in meshes if m.component_has_tag("ShedPan" if shed_test else "KilnBucket")]
                return crystals.is_visible(), lift.get_editor_property("relative_location").z

            def resting(building):
                loaded, height = charge(building)
                return not loaded and (abs(height - 228) < 5 if shed_test else height == 175)

            if not furnace_test:
                assert resting(server), charge(server)
            if phase == 5:
                worker = min(workers, key=lambda u: u.get_actor_location().x)
                point = worker.get_actor_location()
                select(point)
                mines = ue.GameplayStatics.get_all_actors_of_class(guest.get_world(), ue.RealmDeposit)
                mine = min(mines, key=lambda m: (m.get_actor_location() - point).length())
                guest.command_at(screen(mine.get_actor_location()), False, False)
            elif phase == 6 and not furnace_test:
                loaded, height = charge(site)
                if not loaded or (height > 190 if shed_test else height < 425):
                    return False
                ue.log(f"GARDEN {guest_civ} guest charge {charge(site)} host {charge(server)}")
            elif phase == 7 and not furnace_test and not resting(site):
                return False
        stage = phase - 2 if kiln_test or shed_test or furnace_test else phase
        if stage == 5:
            original = {u.get_name() for u in workers}
            assert len(original) == 2 and shutter(site) > .99
            select(home)
        elif stage == 6:
            click(guest_civ + "_U01")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif stage == 7:
            if shutter(site) >= .1:
                return False
            assert len(workers) == 2
            ue.log(f"GARDEN refinery guest shutter {shutter(site)} host {shutter(server)}")
        elif stage == 8:
            new = [u for u in workers if u.get_name() not in original]
            if not new:
                return False
            assert len(new) == 1 and (new[0].get_actor_location() - home - ue.Vector(0, 650, 0)).length() < 1
            select(new[0].get_actor_location())
            elapsed = ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age
            ue.log(f"GARDEN refinery delivery at 650 cm after {elapsed:.2f}s")
        elif stage == 9:
            if shutter(site) < .99:
                return False
            assert guest.get_selection_count() == 1 and len(workers) == 3
            if furnace_test:
                assert own[2] == 0 and remote[2] == 0
                furnace_command("Hit")
            else:
                ue.log("GARDEN PIE passed, crystal shed transfer, launch and host privacy" if shed_test else
                       "GARDEN PIE passed, guest kiln transfer, launch and host privacy" if kiln_test else
                       "GARDEN PIE passed, guest refinery launch and host privacy")
                return True
    elif station_test:
        station = next((b for b in buildings if b.actor_has_tag("FED_B01_Mesh")), None)
        if not station:
            return False
        home = station.get_actor_location()
        server = next(b for b in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmBuilding)
                      if (b.get_actor_location() - home).length() < 1)

        def gate(site):
            meshes = site.get_components_by_class(ue.StaticMeshComponent)
            preview, = [m for m in meshes if m.component_has_tag("StationScout")]
            arms = [abs(m.get_editor_property("relative_rotation").roll)
                    for m in meshes if m.component_has_tag("StationArm")]
            assert len(arms) == 2
            return preview, arms

        remote, closed = gate(server)
        assert not remote.is_visible() and max(closed) < 1, "Private launch visible on host"
        car, angles = gate(station)
        scouts = [u for u in units if u.actor_has_tag("FED_U02_Mesh")]
        if phase == 5:
            original = {u.get_name() for u in scouts}
            assert not car.is_visible() and max(angles) < 1
            select(home)
        elif phase == 6:
            click("FED_U02")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 7:
            if not car.is_visible() or min(angles) < 80:
                return False
            assert all(u.get_name() in original for u in scouts)
            ue.log(f"GARDEN station arms {angles}")
        elif phase == 8:
            if not car.is_visible() or car.get_editor_property("relative_location").x <= 500:
                return False
            ue.log(f"GARDEN station sliding {car.get_editor_property('relative_location')}")
        elif phase == 9:
            new = [u for u in scouts if u.get_name() not in original]
            if not new:
                return False
            elapsed = ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age
            assert 7.9 <= elapsed < 9 and not car.is_visible() and len(new) == 1, elapsed
            assert (new[0].get_actor_location() - home - ue.Vector(0, -850, 0)).length() < 1
            body = next(m for m in new[0].get_components_by_class(ue.StaticMeshComponent)
                        if m.component_has_tag("ScoutBody"))
            assert abs(body.get_world_rotation().yaw + 90) < 1
            select(new[0].get_actor_location())
            ue.log(f"GARDEN station scout after {elapsed:.2f}s " + guest.get_selection_message())
        elif phase == 10:
            if max(angles) > 1:
                return False
            assert not car.is_visible() and guest.get_selection_count() == 1
            ue.log("GARDEN PIE passed, guest station launch and host privacy")
            return True
    elif restoration_test:
        def probe(player, action):
            ue.SystemLibrary.execute_console_command(player.get_world(), "Realm.TestRestoration " + action, player)

        now = ue.GameplayStatics.get_time_seconds(host.get_world())
        if phase == 5:
            if len(buildings) != 2 or len(units) != 3:
                return False
            home = min((b.get_actor_location() for b in buildings), key=lambda p: p.y)
            probe(host, "Setup")
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 5.0)
        elif phase == 6:
            if len(buildings) < 3:
                return False
            select(home + ue.Vector(-2800, -200, 0))
            card = ability_bar(guest)
            assert "万物复苏" in card and "持续 12 秒" in card and "充能剩余" in card, card
            ue.log("GARDEN altar " + card.replace("\n", " "))
        elif phase == 7:
            if "已就绪" not in guest.get_selection_message():
                return False
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
            probe(host, "Flight")
            original = home + ue.Vector(0, -2100, 0)
            for player in (host, guest):
                ue.GameplayStatics.get_player_pawn(player.get_world(), 0).focus_ground(original)
        elif phase == 8:
            rider = next((u for u in units if u.actor_has_tag("EMR_U10_Mesh")), None)
            if not rider:
                return False
            assert host.observed_areas() == guest.observed_areas() == 0
            select(rider.get_actor_location())
            assert "盘旋" in ability_bar(guest), ability_bar(guest)
            probe(host, "Observe")
            probe(guest, "Observe")
        elif phase == 9:
            click("CastSelf")
        elif phase == 10:
            if "护盾 100/100" not in guest.get_selection_message():
                return False
            select(home + ue.Vector(-2800, -200, 0))
            assert guest.cast_element_at(screen(original))
            start_age = now
        elif phase == 11:
            if guest.observed_areas() != 1:
                return False
            assert "充能剩余" in ability_bar(guest) and not host.observed_areas()
            select(next(u for u in units if u.actor_has_tag("EMR_U10_Mesh")).get_actor_location())
        elif phase in (12, 13, 14, 15):
            if now - start_age < {12: 1.3, 13: 2.0, 14: 5.0, 15: 12.7}[phase]:
                return False
            card = ability_bar(guest)
            message = guest.get_selection_message()
            assert "盘旋" in card and "万物复苏" not in ability_bar(host)
            assert host.observed_areas() == 0 and guest.observed_areas() == int(phase < 15)
            assert ("万物复苏生效中" in card) == (phase < 15), card
            assert ("护盾 100/100" in message) == (phase < 14), message
            ue.log(f"GARDEN eagle phase {phase} " + message + " " + card.replace("\n", " "))
            for player in (host, guest):
                probe(player, "Observe")
                if phase != 13:
                    stage = {12: "Shield", 14: "Ward", 15: "Expired"}[phase]
                    ue.SystemLibrary.execute_console_command(player.get_world(), "Realm.TestAbilityScreenshot " + stage, player)
        elif phase == 16:
            ue.log("GARDEN PIE passed, eagle shield expired before restoration")
            return True
    elif cloak_test:
        def probe(player, action):
            ue.SystemLibrary.execute_console_command(player.get_world(), "Realm.TestCloak " + action, player)
            return ue.SystemLibrary.get_console_variable_int_value("Realm.TestCloakSample")

        def check_pair(stage, expected):
            pair = (probe(host, "Read"), probe(guest, "Read"))
            assert pair == expected, (stage, pair, expected)
            for player in (host, guest):
                agents = [u for u in ue.GameplayStatics.get_all_actors_of_class(player.get_world(), ue.RealmUnit)
                          if u.actor_has_tag("FED_U12_Mesh")]
                seat = player.battle_seat()
                if player == guest and stage == "hidden":
                    assert not agents, (stage, seat, "unexpected mech")
                    continue
                assert len(agents) == 1, (stage, seat, "missing or duplicate mech", len(agents))
                meshes = agents[0].get_components_by_class(ue.StaticMeshComponent)
                assert any(m.is_visible() and m.get_editor_property("static_mesh") for m in meshes), (stage, seat)
                assert not agents[0].get_editor_property("hidden"), (stage, seat, "hidden actor")
                shoulder, = [m for m in meshes if m.component_has_tag("OpticalShoulderL")]
                cannon, = [m for m in meshes if m.component_has_tag("OpticalCannon")]
                assert cannon.does_socket_exist("Muzzle") and cannon.is_visible(), (stage, seat, "wrist")
                roll = abs(shoulder.get_editor_property("relative_rotation").roll)
                assert roll < 1 if stage == "fired" else roll > 120, (stage, seat, roll)
                ue.log(f"GARDEN optical {stage} seat={seat} shoulder={roll:.1f}")
            ue.log(f"GARDEN optical {stage} host={pair[0]} guest={pair[1]}")

        if phase == 5:
            scout = next((u for u in units if u.actor_has_tag("ARC_U02_Mesh")), None)
            if not scout:
                return False
            original = scout.get_actor_location()
            select(original)
            ue.GameplayStatics.get_player_pawn(host.get_world(), 0).focus_ground(original)
            assert probe(host, "March") == 1
        elif phase == 6:
            check_pair("hidden", (1, 100))
            click("CastSelf")
        elif phase == 7:
            if "生效中" not in guest.get_selection_message():
                return False
            check_pair("detected", (1, 101))
            for player in (host, guest):
                ue.SystemLibrary.execute_console_command(player.get_world(), "Realm.TestAbilityScreenshot Cloak", player)
            assert probe(host, "Attack") == 1
        elif phase == 8:
            check_pair("fired", (2, 102))
            assert "生效中" in guest.get_selection_message()
            for player in (host, guest):
                ue.SystemLibrary.execute_console_command(player.get_world(), "Realm.TestAbilityScreenshot Fired", player)
            assert probe(host, "Retry") == 1
            ue.log("GARDEN PIE passed, moving cloak detected, attack revealed shooter, immediate recloak rejected")
            return True
    elif scout_test:
        scout_mesh = guest_civ + "_U02_Mesh"
        skill, radius, duration, cooldown, summary = (
            ("幽光", 12, 9, 28, "12 米反隐 9 秒") if wraith_test else
            ("鹰眼", 13, 8, 28, "13 米反隐 8 秒") if elf_test else
            ("望气", 13, 7, 24, "13 米反隐持续 7 秒") if disciple_test
            else ("星辉照明", 12, 8, 26, "12 米反隐区 8 秒"))

        def sample(player, action="Read"):
            ue.SystemLibrary.execute_console_command(player.get_world(), "Realm.TestDetection " + action, player)
            return ue.SystemLibrary.get_console_variable_int_value("Realm.TestCloakSample")

        launchers = "-RealmLauncherExitPIE" in ue.SystemLibrary.get_command_line()
        escorts = "-RealmEscortExitPIE" in ue.SystemLibrary.get_command_line()
        drones = "-RealmDroneExitPIE" in ue.SystemLibrary.get_command_line()
        wings = "-RealmWingExitPIE" in ue.SystemLibrary.get_command_line()
        mechs = "-RealmOpticalExitPIE" in ue.SystemLibrary.get_command_line()
        jammers = "-RealmJammerExitPIE" in ue.SystemLibrary.get_command_line()
        taiyue = "-RealmTaiyueExitPIE" in ue.SystemLibrary.get_command_line()
        carriers = "-RealmSkyCarrierExitPIE" in ue.SystemLibrary.get_command_line()

        def wing_pair(player):
            return [unit for tag in ("FED_U10_Mesh", "FED_U11_Mesh")
                    for unit in ue.GameplayStatics.get_all_actors_with_tag(player.get_world(), tag)]
        rifle_exit = launchers or "-RealmRiflemanExitPIE" in ue.SystemLibrary.get_command_line()

        def launcher_pair(player):
            return [unit for tag in ("FED_U04_Mesh", "FED_U05_Mesh")
                    for unit in ue.GameplayStatics.get_all_actors_with_tag(player.get_world(), tag)]

        def wrecks(player):
            if carriers:
                return ue.GameplayStatics.get_all_actors_with_tag(player.get_world(), "CarrierRemnant")
            if taiyue:
                return ue.GameplayStatics.get_all_actors_with_tag(player.get_world(), "TaiyueRemnant")
            if jammers:
                return ue.GameplayStatics.get_all_actors_with_tag(player.get_world(), "JammerRemnant")
            if mechs:
                return ue.GameplayStatics.get_all_actors_with_tag(player.get_world(), "OpticalRemnant")
            if wings:
                return ue.GameplayStatics.get_all_actors_with_tag(player.get_world(), "WingRemnant")
            if drones:
                return ue.GameplayStatics.get_all_actors_with_tag(player.get_world(), "DroneRemnant")
            tag = "EscortRemnant" if escorts else "RiflemanRemnant" if rifle_exit else "ScoutRemnant"
            return ue.GameplayStatics.get_all_actors_with_tag(player.get_world(), tag)

        def seen():
            if carriers:
                return len(ue.GameplayStatics.get_all_actors_with_tag(guest.get_world(), "FED_U15_Mesh"))
            if taiyue:
                return len(ue.GameplayStatics.get_all_actors_with_tag(guest.get_world(), "FED_U14_Mesh"))
            if jammers:
                return len(ue.GameplayStatics.get_all_actors_with_tag(guest.get_world(), "FED_U13_Mesh"))
            if mechs:
                return len(ue.GameplayStatics.get_all_actors_with_tag(guest.get_world(), "FED_U12_Mesh"))
            if wings:
                return len(wing_pair(guest))
            if drones:
                return len(ue.GameplayStatics.get_all_actors_with_tag(guest.get_world(), "FED_U09_Mesh"))
            if launchers:
                return len(launcher_pair(guest))
            tag = "FED_U07_Mesh" if escorts else "FED_U03_Mesh" if rifle_exit else "FED_U02_Mesh"
            return len(ue.GameplayStatics.get_all_actors_with_tag(guest.get_world(), tag))

        if phase == 5:
            scout = next((u for u in units if u.actor_has_tag(scout_mesh)), None)
            if not scout:
                return False
            select(scout.get_actor_location())
            message = guest.get_selection_message()
            assert skill in message and f"反隐 {radius} 米" in message and f"持续 {duration} 秒" in message, message
            card = ability_bar(guest)
            assert skill in card and "无消耗" in card and f"冷却 {cooldown} 秒" in card, card
            assert summary in card, card
            assert not ability_bar(host)
            assert sample(host, "Setup") == 1
        elif phase == 6:
            assert (sample(host), sample(guest)) == (1, 100)
            ue.log("GARDEN cloak before scan owner=1 detected=0")
            # Let Slate update button visibility after selection.
            click("CastSelf")
        elif phase == 7:
            message = guest.get_selection_message()
            if "生效中" not in message:
                return False
            assert skill not in host.get_selection_message()
            assert (sample(host), sample(guest)) == (1, 101)
            ue.log("GARDEN cloak during scan owner=1 detected=1")
            card = ability_bar(guest)
            assert "冷却剩余" in card and not ability_bar(host), card
            ue.log("GARDEN ability bar " + card.replace("\n", " "))
            for unit in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmUnit):
                if unit.actor_has_tag("FED_U02_Mesh"):
                    pixel = ue.GameplayStatics.project_world_to_screen(host, unit.get_actor_location(), False)
                    if pixel is not None:
                        host.select_screen(pixel, pixel, False, False)
                        if "光学扫描" in ability_bar(host):
                            break
            assert "光学扫描" in ability_bar(host) and skill in ability_bar(guest)
            assert "半径 14 米反隐 6 秒" in ability_bar(host), ability_bar(host)
            assert summary in ability_bar(guest), ability_bar(guest)
            if "-RealmScoutModelPIE" in ue.SystemLibrary.get_command_line():
                meshes = unit.get_components_by_class(ue.StaticMeshComponent)
                assert len([p for p in meshes if p.component_has_tag("ScoutWheel")]) == 4
                assert len([p for p in meshes if p.component_has_tag("ScoutShutter")]) == 2
                host.command_at(pixel, False, False)
            ue.log("GARDEN scout " + message)
            for player in (host, guest):
                ue.SystemLibrary.execute_console_command(player.get_world(), "Realm.TestAbilityScreenshot Scan", player)
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 8:
            elapsed = ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age
            if wraith_test and (1 < elapsed < 4 or elapsed >= duration + .4):
                poses = []
                for player in (host, guest):
                    scout, = [actor for actor in ue.GameplayStatics.get_all_actors_of_class(player.get_world(), ue.RealmUnit)
                              if actor.actor_has_tag(scout_mesh)]
                    assert not scout.get_editor_property("hidden")
                    parts = scout.get_components_by_class(ue.StaticMeshComponent)
                    lantern, = [m for m in parts if m.component_has_tag("WraithScoutLantern")]
                    z = lantern.get_editor_property("relative_location").z
                    poses.append(round(z, 1))
                    assert (z > 90 if elapsed < 4 else z < 12), poses
                ue.log(f"GARDEN wraith both seats elapsed={elapsed:.2f} lamp={poses}")
            if elf_test and (1 < elapsed < 4 or elapsed >= 8.4):
                poses = []
                for player in (host, guest):
                    scout, = [actor for actor in ue.GameplayStatics.get_all_actors_of_class(player.get_world(), ue.RealmUnit)
                              if actor.actor_has_tag(scout_mesh)]
                    assert not scout.get_editor_property("hidden")
                    meshes = scout.get_components_by_class(ue.StaticMeshComponent)
                    crest, = [m for m in meshes if m.component_has_tag("ElfScoutPlume")]
                    head = crest.get_attach_parent()
                    pitch = head.get_editor_property("relative_rotation").pitch
                    slope = crest.get_editor_property("relative_rotation").pitch
                    poses.append((round(pitch, 1), round(slope, 1)))
                    assert (pitch > 16 and abs(slope) < 3 if elapsed < 4 else pitch < 4 and slope > 35), poses
                ue.log(f"GARDEN elf both seats elapsed={elapsed:.2f} poses={poses}")
            if disciple_test and (1 < elapsed < 4 or elapsed >= 8.1):
                poses = []
                for player in (host, guest):
                    scout, = [actor for actor in ue.GameplayStatics.get_all_actors_of_class(player.get_world(), ue.RealmUnit)
                              if actor.actor_has_tag(scout_mesh)]
                    parts = scout.get_components_by_class(ue.StaticMeshComponent)
                    leaf, = [part for part in parts if part.component_has_tag("DiscipleLeaf")]
                    sleeve = leaf.get_attach_parent().get_attach_parent()
                    pitch = sleeve.get_editor_property("relative_rotation").pitch
                    poses.append((leaf.is_visible(), round(pitch, 1)))
                    assert (not leaf.is_visible() and pitch > 35 if elapsed < 4
                            else leaf.is_visible() and abs(pitch) < 6), poses
                ue.log(f"GARDEN disciple both seats elapsed={elapsed:.2f} poses={poses}")
            if "-RealmFamiliarPIE" in ue.SystemLibrary.get_command_line() and (1 < elapsed < 4 or elapsed >= 8.1):
                for player in (host, guest):
                    ears = [abs(part.get_editor_property("relative_rotation").roll)
                            for actor in ue.GameplayStatics.get_all_actors_of_class(player.get_world(), ue.RealmUnit)
                            if actor.actor_has_tag(scout_mesh)
                            for part in actor.get_components_by_class(ue.StaticMeshComponent)
                            if part.component_has_tag("FamiliarEar")]
                    assert len(ears) == 2 and (min(ears) > 40 if elapsed < 4 else max(ears) < 6), (elapsed, ears)
                ue.log(f"GARDEN familiar both seats elapsed={elapsed:.2f} ears={ears}")
            if "-RealmScoutModelPIE" in ue.SystemLibrary.get_command_line() and (1 < elapsed < 4 or elapsed >= 8.1):
                parts = [part for actor in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmUnit)
                         if actor.actor_has_tag("FED_U02_Mesh")
                         for part in actor.get_components_by_class(ue.StaticMeshComponent)
                         if part.component_has_tag("ScoutShutter")]
                assert parts
                travel = max(abs(part.get_editor_property("relative_location").y) for part in parts)
                assert (travel > 20 if elapsed < 4 else travel < .1), (elapsed, travel)
            if elapsed < (duration + .4 if wraith_test or elf_test else 8.1):
                return False
            message = guest.get_selection_message()
            assert "冷却" in message and "生效中" not in message, message
            ue.log("GARDEN host " + ability_bar(host).replace("\n", " "))
            assert (sample(host), sample(guest)) == (1, 100)
            ue.log("GARDEN cloak after scan owner=1 detected=0")
            ue.SystemLibrary.execute_console_command(guest.get_world(), "Realm.TestAbilityScreenshot ScanEnd", guest)
            ue.log("GARDEN scout " + message)
        elif phase == 9:
            if "右键自身" not in guest.get_selection_message():
                return False
            scout = next(u for u in units if u.actor_has_tag(scout_mesh))
            guest.command_at(screen(scout.get_actor_location()), False, False)
        elif phase == 10:
            if "生效中" not in guest.get_selection_message():
                return False
            if "-RealmScoutExitPIE" not in ue.SystemLibrary.get_command_line():
                ue.log("GARDEN PIE passed, guest " + guest.get_selection_message())
                return True
            assert seen() == 0
            assert sample(host, "Pair") == 2
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 11:
            if seen() != 2:
                return False
            if carriers:
                if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 1.25:
                    return False
                for player in (host, guest):
                    ships = ue.GameplayStatics.get_all_actors_with_tag(player.get_world(), "FED_U15_Mesh")
                    counts = []
                    for ship in ships:
                        assert not ship.get_editor_property("hidden")
                        pieces = ship.get_components_by_class(ue.StaticMeshComponent)
                        lights = [m for m in pieces if m.component_has_tag("CarrierLight")]
                        doors = [m for m in pieces if m.component_has_tag("CarrierDoor")]
                        assert len(lights) == 6 and len(doors) == 2
                        count = sum(m.is_visible() for m in lights)
                        assert all((abs(m.get_editor_property("relative_rotation").roll) > 85) == bool(count) for m in doors)
                        counts.append(count)
                    assert sorted(counts) == [0, 6], counts
                    ue.log(f"GARDEN carrier seat={player.battle_seat()} escorts={counts}")
            if taiyue or jammers:
                if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < .85:
                    return False
                for player in (host, guest):
                    tag = "FED_U14_Mesh" if taiyue else "FED_U13_Mesh"
                    pair = ue.GameplayStatics.get_all_actors_with_tag(player.get_world(), tag)
                    tilts = []
                    for unit in pair:
                        meshes = unit.get_components_by_class(ue.StaticMeshComponent)
                        part_tag = "TaiyuePlateR" if taiyue else "JammerDish"
                        part, = [m for m in meshes if m.component_has_tag(part_tag)]
                        assert part.is_visible() and not unit.get_editor_property("hidden")
                        angle = part.get_editor_property("relative_rotation")
                        tilts.append(abs(angle.yaw if taiyue else angle.pitch))
                    assert len(tilts) == 2 and min(tilts) < 2 and max(tilts) > 75, tilts
                    ue.log(f"GARDEN {part_tag} seat={player.battle_seat()} angles={tilts}")
            if launchers:
                for player in (host, guest):
                    pair = launcher_pair(player)
                    assert len(pair) == 2 and all(not actor.get_editor_property("hidden") for actor in pair)
                    for unit, tag in zip(pair, ("RiflemanTube", "RiflemanRailL")):
                        assert any(p.is_visible() and p.component_has_tag(tag)
                                   for p in unit.get_components_by_class(ue.StaticMeshComponent))
                ue.log("GARDEN both seats see the tube and launcher rack")
            elif wings:
                for player in (host, guest):
                    pair = wing_pair(player)
                    assert len(pair) == 2
                    for plane, tag in zip(pair, ("FlightMissileL", "FlightDoorL")):
                        assert not plane.get_editor_property("hidden")
                        assert any(m.is_visible() and m.component_has_tag(tag)
                                   for m in plane.get_components_by_class(ue.StaticMeshComponent))
                ue.log("GARDEN both seats see interceptor and bomber")
            elif mechs:
                for player in (host, guest):
                    pair = ue.GameplayStatics.get_all_actors_with_tag(player.get_world(), "FED_U12_Mesh")
                    assert len(pair) == 2
                    for unit in pair:
                        assert not unit.get_editor_property("hidden")
                        assert any(m.is_visible() and m.component_has_tag("OpticalCannon")
                                   for m in unit.get_components_by_class(ue.StaticMeshComponent))
                ue.log("GARDEN both seats see both optical mechs")
            elif drones:
                for player in (host, guest):
                    pair = ue.GameplayStatics.get_all_actors_with_tag(player.get_world(), "FED_U09_Mesh")
                    assert len(pair) == 2
                    for unit in pair:
                        meshes = unit.get_components_by_class(ue.StaticMeshComponent)
                        assert not unit.get_editor_property("hidden")
                        assert sum(m.is_visible() and m.component_has_tag("DroneRotor") for m in meshes) == 4
                        for side in ("L", "R"):
                            assert any(m.is_visible() and m.component_has_tag("DroneTool" + side) for m in meshes)
                ue.log("GARDEN both seats see both drones")
            elif escorts:
                for player in (host, guest):
                    pair = ue.GameplayStatics.get_all_actors_with_tag(player.get_world(), "FED_U07_Mesh")
                    assert len(pair) == 2
                    for car in pair:
                        meshes = car.get_components_by_class(ue.StaticMeshComponent)
                        assert not car.get_editor_property("hidden")
                        assert sum(m.is_visible() and m.component_has_tag("EscortWheel") for m in meshes) == 4
                        assert any(m.is_visible() and m.component_has_tag("EscortTurret") for m in meshes)
                ue.log("GARDEN both seats see both escorts")
            elif rifle_exit:
                for player in (host, guest):
                    pair = ue.GameplayStatics.get_all_actors_with_tag(player.get_world(), "FED_U03_Mesh")
                    assert len(pair) == 2
                    for soldier in pair:
                        gun, = [part for part in soldier.get_components_by_class(ue.StaticMeshComponent)
                                if part.component_has_tag("RiflemanRifle")]
                        assert gun.is_visible() and not soldier.get_editor_property("hidden")
                ue.log("GARDEN both seats see both rifles")
            assert sample(host, "Hide") == 1
        elif phase == 12:
            if seen() != 1:
                return False
            assert not wrecks(host) and not wrecks(guest)
            assert sample(host, "Wreck") == 2
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 13:
            if seen() or ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < (1.15 if carriers else 1.04 if taiyue else .55):
                return False
            counts = tuple(len(wrecks(p)) for p in (host, guest))
            assert counts == (2, 1), counts
            if launchers:
                for player, expected in ((host, [False, True]), (guest, [False])):
                    racks = [any(m.component_has_tag("RiflemanRack") for m in actor.get_components_by_class(ue.StaticMeshComponent))
                             for actor in wrecks(player)]
                    assert sorted(racks) == expected, racks
                ue.log("GARDEN host witnessed tube and rack, guest witnessed tube only")
            if wings:
                for player, expected in ((host, [False, True]), (guest, [False])):
                    types = []
                    for wreck in wrecks(player):
                        pieces = wreck.get_components_by_class(ue.StaticMeshComponent)
                        types.append(any(m.component_has_tag("FlightDoorL") for m in pieces))
                        body = next(m for m in pieces if m.component_has_tag("FlightBody"))
                        rig = body.get_attach_parent()
                        assert rig.get_editor_property("relative_location").z < -50
                    assert sorted(types) == expected, types
                ue.log("GARDEN host saw both falls, guest only interceptor")
            for player in (host, guest):
                for wreck in wrecks(player):
                    assert not wreck.get_actor_enable_collision()
                    meshes = wreck.get_components_by_class(ue.StaticMeshComponent)
                    if wings:
                        continue
                    if carriers:
                        deck = next(m for m in meshes if m.component_has_tag("CarrierDeck"))
                        assert deck.get_attach_parent().get_editor_property("relative_rotation").roll > 30
                        assert not any(m.is_visible() and m.component_has_tag("CarrierLight") for m in meshes)
                        continue
                    if taiyue:
                        body = next(m for m in meshes if m.component_has_tag("TaiyueBody"))
                        assert body.get_editor_property("relative_rotation").pitch < -55
                        assert body.get_editor_property("relative_location").z < 120
                        continue
                    if jammers:
                        antenna = next(m for m in meshes if m.component_has_tag("JammerAntenna"))
                        assert antenna.get_editor_property("relative_rotation").pitch > 65
                        continue
                    if mechs:
                        body = next(m for m in meshes if m.component_has_tag("OpticalBody"))
                        assert body.get_editor_property("relative_location").z < 90
                        assert body.get_editor_property("relative_rotation").pitch < -30
                        ue.log(f"GARDEN optical kneel seat={player.battle_seat()}")
                        continue
                    if drones:
                        hull = next(m for m in meshes if m.component_has_tag("DroneBody"))
                        assert hull.get_editor_property("relative_rotation").roll > 30
                        assert hull.get_editor_property("relative_location").z < -50
                    elif escorts:
                        wheels = [m for m in meshes if m.component_has_tag("EscortWheel")]
                        assert len(wheels) == 4
                        assert sum(abs(w.get_editor_property("relative_location").y) < 90 for w in wheels) == 2
                    elif rifle_exit:
                        body = next(p for p in meshes if p.component_has_tag("RiflemanBody"))
                        assert body.get_editor_property("relative_location").z < 65
                    else:
                        body = next(p for p in meshes if p.component_has_tag("ScoutBody"))
                        assert body.get_editor_property("relative_rotation").roll > 8
            kind = ("carrier" if carriers else "taiyue" if taiyue else "jammer" if jammers else "optical" if mechs else "wing" if wings
                    else "drone" if drones else "escort" if escorts else "rifleman" if rifle_exit else "scout")
            ue.log(f"GARDEN {kind} visible losses={counts}, sight loss clean")
        elif phase == 14:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 2.2:
                return False
            assert not wrecks(host) and not wrecks(guest)
            ue.log("GARDEN PIE passed, guest saw only witnessed loss and both worlds cleared")
            return True
    elif phase == 5:
        if len(buildings) != 2 or len(units) != 3:
            return False
        home = min((b.get_actor_location() for b in buildings), key=lambda p: p.y)
        ue.log(f"GARDEN roster home {home}")
        original = {u.get_name() for u in units}
        # Only accelerate the PIE simulation. Construction, age costs and unit
        # production use the ordinary wallet, work queues and server step.
        ue.GameplayStatics.set_global_time_dilation(host.get_world(), 5.0)
        mines = ue.GameplayStatics.get_all_actors_of_class(guest.get_world(), ue.RealmDeposit)
        mine = min(mines, key=lambda m: ue.MathLibrary.vector_distance(m.get_actor_location(), home))
        for worker in units:
            if worker.get_actor_location().y > home.y + 2000:
                select(worker.get_actor_location())
                if harvest_test:
                    soldier_name = worker.get_name()
                    card = ability_bar(guest)
                    assert "上限 100 庭晶" in card and "满载减伤 10%" in card and "本趟 0 庭晶（空载）" in card, card
                    ue.log("GARDEN initial " + card)
                guest.command_at(screen(mine.get_actor_location()), False, False)
        click(guest_civ + "_B04")
        assert guest.confirm_building(screen(school_site("B04")))
    elif phase == 6:
        if len(buildings) < 3:
            if siege_test and frames - last == 20:
                ue.log("GARDEN siege power site " + guest.get_selection_message())
            if direction_test and frames - last == 20:
                ue.log("GARDEN tower response " + guest.get_selection_message())
            return False
        click(guest_civ + "_B03")
        assert guest.confirm_building(screen(school_site("B03")))
    elif phase == 7:
        if len(buildings) < 4:
            return False
        click(guest_civ + "_B06")
        assert guest.confirm_building(screen(school_site("B06")))
    elif phase == 8:
        if len(buildings) < 5:
            return False
        if sidebar_test:
            click("TabResearch")
        if volley_test or health_test or barrier_test or wind_test or root_test or tempo_test or air_control_test or shatter_test or weapon_skills_test:
            select(home + ue.Vector(-1400, -1400, 0))
        else:
            select(school_site("B06") + ue.Vector(-100, -100, 0))
    elif harvest_test:
        assert host.observed_studies() == 0
        if phase == 9:
            click("NGT_T01")
            click("Age2")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 10:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 83 or guest.observed_balance() < 550:
                return False
            assert guest.observed_studies() == 1
            click("NGT_T02")
        elif phase == 11:
            if guest.observed_studies() != 2:
                return False
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
            worker = next(u for u in units if u.get_name() == soldier_name)
            select(worker.get_actor_location())
            fleet = [u for u in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmUnit)
                     if u.actor_has_tag("FED_U01_Mesh")]
            assert len(fleet) == 2, len(fleet)
            origin = fleet[0].get_actor_location()
            idle_pixel = ue.GameplayStatics.project_world_to_screen(host, fleet[1].get_actor_location(), False)
            pixel = ue.GameplayStatics.project_world_to_screen(host, origin, False)
            host.select_screen(pixel, pixel, False, False)
            card = ability_bar(host)
            assert "自动卸载" in card and "上限 100 庭晶" in card and "本趟 0 庭晶（空载）" in card, card
            deposits = ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmDeposit)
            mine = min(deposits, key=lambda m: ue.MathLibrary.vector_distance(m.get_actor_location(), origin))
            host.command_at(ue.GameplayStatics.project_world_to_screen(host, mine.get_actor_location(), False), False, False)
            original = {"idle": idle_pixel, "unloaded": False, "checked_host": False}
        elif phase in (12, 13):
            card = ability_bar(guest)
            assert "上限 130 庭晶" in card and "满载减伤 20%" in card, card
            local = ability_bar(host)
            assert "自动卸载" in local and "上限 100 庭晶" in local and "满载减伤" not in local, local
            if not original["checked_host"] and "本趟 100 庭晶（满载）" in local:
                ue.log("GARDEN host loaded " + local)
                ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestAbilityScreenshot Load", host)
                idle = original["idle"]
                host.select_screen(idle, idle, False, False)
                assert "本趟 0 庭晶（空载）" in ability_bar(host), ability_bar(host)
                ue.log("GARDEN host idle " + ability_bar(host))
                original["checked_host"] = True
            if phase == 12:
                if "本趟 130 庭晶（满载）" not in card:
                    return False
                ue.log("GARDEN loaded " + card)
                ue.SystemLibrary.execute_console_command(guest.get_world(), "Realm.TestAbilityScreenshot Load", guest)
            else:
                if "本趟 0 庭晶（空载）" in card:
                    original["unloaded"] = True
                if not original["unloaded"] or not original["checked_host"]:
                    return False
                ue.log("GARDEN PIE passed, host full and idle workers, guest loaded and unloaded")
                return True
    elif weapon_skills_test:
        if phase == 9:
            click("EMR_U05")
        elif phase == 10:
            archer = next((u for u in units if u.actor_has_tag("EMR_U05_Mesh")), None)
            if not archer:
                return False
            select(archer.get_actor_location())
            message = guest.get_selection_message()
            assert "穿羽" in message and "追加 24" in message and "自动触发" in message, message
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestFeather Spawn", host)
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase in (11, 12, 13):
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < (phase - 11) * 1.6 + 0.65:
                return False
            message = guest.get_selection_message()
            ue.log("GARDEN feather " + message)
            assert "穿羽" in message and ("自动触发" if phase == 11 else "冷却") in message, message
            ue.SystemLibrary.execute_console_command(guest.get_world(), "Realm.TestFeather Observe", guest)
            if phase == 13:
                ue.log("GARDEN PIE passed, guest 穿羽 on Federation aircraft")
                return True
    elif volley_test:
        if phase == 9:
            click("FED_U04")
        elif phase == 10:
            shooter = next((u for u in units if u.actor_has_tag("FED_U04_Mesh")), None)
            if not shooter:
                return False
            original = shooter.get_actor_location()
            select(original)
            message = guest.get_selection_message()
            assert "锁定齐射" in message and "16 米" in message and "Ctrl" in message, message
            # A failed pick must not mask the next order or consume the skill.
            assert not guest.cast_element_at(ue.Vector2D(-10000, -10000))
            feedback = guest.get_selection_message()
            ue.log("GARDEN volley missed " + feedback)
            assert "可见的敌军" in feedback, feedback
            select(original)
            assert "锁定齐射" in guest.get_selection_message(), guest.get_selection_message()
            assert not guest.cast_element_at(screen(original))
            assert "可见的敌军" in guest.get_selection_message(), guest.get_selection_message()
            assert "冷却剩余" not in ability_bar(guest)
            assert "可见的敌军" not in host.get_selection_message()
            ue.log("GARDEN volley " + message.replace("\n", " "))
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestVolley", host)
        elif phase == 11:
            target = next((u for u in units if u.actor_has_tag("NGT_U01_Mesh")
                           and ue.MathLibrary.vector_distance(original, u.get_actor_location()) < 1000), None)
            if not target:
                return False
            assert guest.cast_element_at(screen(target.get_actor_location()))
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 12:
            message = guest.get_selection_message()
            assert "锁定齐射" in message and "引导中" in message, message
            ue.log("GARDEN volley " + message.replace("\n", " "))
        elif phase == 13:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 2.4:
                return False
            message = guest.get_selection_message()
            assert "锁定齐射" in message and "引导中" not in message and "冷却 " in message, message
            ue.log("GARDEN PIE passed, guest " + message.replace("\n", " "))
            return True
    elif shatter_test:
        def tank_parts(player):
            vehicle = next(u for u in ue.GameplayStatics.get_all_actors_of_class(player.get_world(), ue.RealmUnit)
                           if u.actor_has_tag("FED_U06_Mesh"))
            meshes = vehicle.get_components_by_class(ue.StaticMeshComponent)
            for tag in ("TankRail", "TankTrack", "TankCell"):
                assert sum(p.component_has_tag(tag) for p in meshes) == 2, tag
            return sum(p.is_visible() and p.component_has_tag("TankCell") for p in meshes)

        if phase == 9:
            click("NGT_U04")
        elif phase == 10:
            guard = next((u for u in units if u.actor_has_tag("NGT_U04_Mesh")), None)
            if not guard:
                return False
            select(guard.get_actor_location())
            message = guest.get_selection_message()
            assert "碎甲" in message and "穿甲伤害提高 20%" in message and "16 米" in message, message
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestShatter Spawn", host)
        elif phase == 11:
            tank = next((u for u in units if u.actor_has_tag("FED_U06_Mesh")), None)
            if not tank:
                return False
            assert guest.cast_element_at(screen(tank.get_actor_location()))
            assert tank_parts(guest) == 0
        elif phase == 12:
            message = guest.get_selection_message()
            assert "碎甲" in message and "冷却" in message, message
            soldier_name = next(u for u in units if u.actor_has_tag("NGT_U04_Mesh")).get_name()
            ue.log("GARDEN shatter " + message)
            ue.SystemLibrary.execute_console_command(guest.get_world(), "Realm.TestShatter Observe", guest)
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 13:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 2.5:
                return False
            owner_cells, enemy_cells = tank_parts(host), tank_parts(guest)
            ue.log(f"GARDEN rail tank owner={owner_cells} enemy={enemy_cells}")
            assert owner_cells == 2 and enemy_cells == 0
            ue.SystemLibrary.execute_console_command(guest.get_world(), "Realm.TestShatter Observe", guest)
        elif phase == 14:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 5.4:
                return False
            ue.SystemLibrary.execute_console_command(guest.get_world(), "Realm.TestShatter Observe", guest)
            caster_alive = any(u.get_name() == soldier_name for u in units)
            message = guest.get_selection_message()
            ue.log("GARDEN shatter caster_alive=%s selection=%s" % (caster_alive, message))
            if caster_alive:
                assert "冷却" in message and "碎甲" in message, message
            else:
                assert guest.get_selection_count() == 0 and "碎甲" not in message, message
            ue.log("GARDEN PIE passed, guest 碎甲 on Federation tank")
            return True
    elif air_control_test:
        if phase == 9:
            click("TAI_U05")
        elif phase == 10:
            archer = next((u for u in units if u.actor_has_tag("TAI_U05_Mesh")), None)
            if not archer:
                return False
            select(archer.get_actor_location())
            message = guest.get_selection_message()
            assert "雷缚" in message and "修为" in message and "19 米" in message, message
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestAirControl Spawn", host)
        elif phase == 11:
            plane = next((u for u in units if u.actor_has_tag("FED_U10_Mesh")), None)
            if not plane:
                return False
            original = plane.get_actor_location()
            assert guest.cast_element_at(screen(plane.get_actor_location()))
        elif phase == 12:
            message = guest.get_selection_message()
            assert "雷缚" in message and "冷却" in message, message
            ue.log("GARDEN air " + message.replace("\n", " / "))
            ue.SystemLibrary.execute_console_command(guest.get_world(), "Realm.TestAirControl Observe", guest)
            planes = ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmUnit)
            aircraft = min(planes, key=lambda u: ue.MathLibrary.vector_distance(u.get_actor_location(), original))
            assert ue.MathLibrary.vector_distance(aircraft.get_actor_location(), original) < 100
            plane_name = aircraft.get_name()
            original = aircraft.get_actor_location()
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestAirControl Move", host)
        elif phase == 13:
            elapsed = ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age
            if elapsed < 1.5:
                return False
            planes = ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmUnit)
            current = next(u for u in planes if u.get_name() == plane_name).get_actor_location()
            speed = ue.MathLibrary.vector_distance(current, original) / elapsed
            ue.log("GARDEN air speed %.1f cm/s" % speed)
            assert abs(speed - 720) < 65, speed
            ue.log("GARDEN PIE passed, guest 雷缚 and host flight")
            return True
    elif tempo_test:
        if phase == 9:
            click("FED_U03")
        elif phase == 10:
            soldier = next((u for u in units if u.actor_has_tag("FED_U03_Mesh")), None)
            if not soldier:
                return False
            select(soldier.get_actor_location())
            message = guest.get_selection_message()
            assert "短点射" in message and "攻击间隔缩短 20%" in message and "持续 6 秒" in message, message
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
            guest.command_at(screen(soldier.get_actor_location()), False, False)
        elif phase == 11:
            message = guest.get_selection_message()
            assert "短点射" in message and "剩余" in message, message
            ue.log("GARDEN tempo " + message)
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 12:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 6.2:
                return False
            message = guest.get_selection_message()
            assert "短点射" in message and "冷却" in message, message
            ue.log("GARDEN tempo " + message)
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 5.0)
        elif phase == 13:
            if "右键自身" not in guest.get_selection_message():
                return False
            soldier = next(u for u in units if u.actor_has_tag("FED_U03_Mesh"))
            guest.command_at(screen(soldier.get_actor_location()), False, False)
        elif phase == 14:
            message = guest.get_selection_message()
            assert "短点射" in message and "剩余" in message, message
            ue.log("GARDEN PIE passed, guest " + message)
            return True
    elif periodic_test:
        def observe_cart():
            for player in (host, guest):
                cart, = [u for u in ue.GameplayStatics.get_all_actors_of_class(player.get_world(), ue.RealmUnit)
                         if u.actor_has_tag("NGT_U08_Mesh")]
                if cart.get_editor_property("hidden"):
                    continue
                pieces = cart.get_components_by_class(ue.StaticMeshComponent)
                arm, = [p for p in pieces if p.component_has_tag("CorrosionCartArm")]
                jar, = [p for p in pieces if p.component_has_tag("CorrosionCartJar")]
                pitch = arm.get_editor_property("relative_rotation").pitch
                offset = jar.get_editor_property("relative_location").x
                if pitch < -70:
                    corrosion_poses[player].add("raised")
                if jar.is_visible() and offset > 350:
                    corrosion_poses[player].add("launched")
                if "launched" in corrosion_poses[player] and jar.is_visible() and offset < -230 and abs(pitch) < 1:
                    corrosion_poses[player].add("reloaded")

        if phase == 9:
            click("Age2")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 10:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 63 or guest.observed_balance() < 800:
                return False
            click("NGT_B07")
            assert guest.confirm_building(screen(school_site("B07")))
        elif phase == 11:
            if len(buildings) < 6 or guest.observed_balance() < 610:
                return False
            select(school_site("B07"))
        elif phase == 12:
            click("NGT_U08")
        elif phase == 13:
            catapult = next((u for u in units if u.actor_has_tag("NGT_U08_Mesh")), None)
            if not catapult:
                return False
            if corrosion_cart_test:
                corrosion_poses.update({host: set(), guest: set()})
            select(catapult.get_actor_location())
            message = guest.get_selection_message()
            assert "腐蚀" in message and "每秒 22" in message and "自动触发" in message, message
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestCorrosion Spawn", host)
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase in (14, 15, 16):
            if corrosion_cart_test:
                observe_cart()
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < (0.65, 1.65, 6.65)[phase-14]:
                return False
            message = guest.get_selection_message()
            ue.log("GARDEN periodic " + message)
            assert "腐蚀" in message and "冷却" in message, message
            ue.SystemLibrary.execute_console_command(guest.get_world(), "Realm.TestCorrosion Observe", guest)
            if phase == 16:
                if corrosion_cart_test:
                    for player in (host, guest):
                        observed = sorted(corrosion_poses[player])
                        ue.log(f"GARDEN acid host={player == host} poses={observed}")
                        assert observed == ["launched", "raised", "reloaded"], observed
                ue.log("GARDEN PIE passed, guest 腐蚀 on Federation barracks")
                return True
    elif siege_test or dash_test or facility_test:
        factory_site = school_site("B08") if siege_test else home + ue.Vector(0, -2600, 0)

        def check_gun_pose(deployed):
            vehicle = next(u for u in units if u.actor_has_tag("FED_U08_Mesh"))
            meshes = vehicle.get_components_by_class(ue.StaticMeshComponent)
            feet = [p.get_editor_property("relative_location").z for p in meshes if p.component_has_tag("SiegeFoot")]
            barrel = next(p for p in meshes if p.component_has_tag("SiegeBarrel"))
            pitch = barrel.get_editor_property("relative_rotation").pitch
            ue.log(f"GARDEN siege pose feet={feet} pitch={pitch:.1f}")
            assert len(feet) == 4 and all(abs(z + (102 if deployed else 50)) < .1 for z in feet)
            assert abs(pitch - (32 if deployed else 0)) < .1

        if phase == 9:
            if grid_test:
                click("FED_T10")
            click("Age2")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 10 and returning_to_base:
            returning_to_base = False
            click(guest_civ + "_B07")
            assert guest.confirm_building(screen(home + ue.Vector(0, -2600, 0)))
        elif phase == 10:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < (83 if grid_test else 63):
                return False
            if guest.observed_balance() < (1350 if grid_test else 800):
                return False
            if grid_test:
                assert guest.observed_studies() == 1
                click("FED_T11")
            if sidebar_test:
                click("TabBase")
                last = frames
                returning_to_base = True
                return False
            click(guest_civ + "_B07")
            assert guest.confirm_building(screen(factory_site))
        elif phase == 11:
            cost = {"ARC": 275, "TAI": 320, "NGT": 260}[guest_civ] if dash_test else 680
            if siege_test and frames - last == 20:
                ue.log("GARDEN siege factory site " + guest.get_selection_message())
            if len(buildings) < 6 or guest.observed_balance() < cost:
                return False
            if grid_test and guest.observed_studies() != 2:
                return False
            select(factory_site)
        elif facility_test:
            if factory_art:
                plant = next(b for b in buildings if b.actor_has_tag("FED_B07_Mesh"))
                server_plant = next(b for b in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmBuilding)
                                    if (b.get_actor_location() - plant.get_actor_location()).length() < 1)

                def part(tag, actor=plant):
                    matches = [m for m in actor.get_components_by_class(ue.StaticMeshComponent)
                               if m.component_has_tag("Factory" + tag)]
                    assert len(matches) == 1, tag
                    return matches[0]

                for tag in ("Relay", "Heavy", "Drone", "Gate"):
                    assert not part(tag, server_plant).is_visible(), "Private factory state on host " + tag
                if phase == 12:
                    assert part("Light").is_visible() and not part("Relay").is_visible()
                    ue.GameplayStatics.get_player_pawn(guest.get_world(), 0).focus_ground(plant.get_actor_location())
                if phase == 13:
                    assert part("Light").is_visible() and not part("Heavy").is_visible()
                    ue.log("GARDEN switch crane " + str(part("Crane").get_editor_property("relative_location")))
            if phase == 12:
                card = ability_bar(guest)
                assert "切换生产线" in card and "常规线" in card and "未供电" in card, card
                assert ("停产 3 秒" if grid_test else "停产 5 秒") in card and "匹配 110%" in card, card
                ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
                start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
                click("FED_A18")
                if sidebar_test:
                    click("TabSpecial")
                ue.log("GARDEN facility switch requested")
            elif phase == 13:
                if "停产剩余" not in ability_bar(guest):
                    return False
                ue.log("GARDEN ability bar " + ability_bar(guest).replace("\n", " "))
                assert "转入重装线" in ability_bar(guest)
                if sidebar_test:
                    click("FED_A16")
                else:
                    select(home + ue.Vector(1400, -1400, 0))
            elif phase == 14:
                card = ability_bar(guest)
                assert "电力调度" in card and "射击间隔缩短 20%" in card, card
                assert ("冷却 4 秒" if grid_test else "冷却 5 秒") in card, card
                assert host.observed_studies() == 0
                guest.command_at(screen(home + ue.Vector(0, -2600, 0)), False, False)
                ue.log("GARDEN facility power requested")
            elif phase == 15:
                if "冷却剩余" not in ability_bar(guest):
                    return False
                ue.log("GARDEN ability bar " + ability_bar(guest).replace("\n", " "))
                if grid_test:
                    ue.SystemLibrary.execute_console_command(guest.get_world(), "Realm.TestAbilityScreenshot Power", guest)
                if sidebar_test:
                    click("TabGround")
                select(home + ue.Vector(0, -2600, 0))
            elif phase == 16:
                if "停产剩余" in ability_bar(guest):
                    return False
                card = ability_bar(guest)
                assert "已供电" in card and "匹配 137.5%" in card and "其他 125%" in card, card
                assert "重装线" in card.split("\n")[0] and "转入" not in card, card
                duration = ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age
                assert (3 if grid_test else 5) - 0.1 <= duration < (4 if grid_test else 6), duration
                ue.log(f"GARDEN factory switched after {duration:.2f}s " + card.replace("\n", " "))
                if factory_art:
                    assert part("Heavy").is_visible() and part("Relay").is_visible() and not part("Light").is_visible()
                    ue.log("GARDEN factory locked and powered on guest only")
                click("FED_U09" if factory_art else "FED_U08")
                start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
            elif phase == 17:
                if grid_test:
                    ue.SystemLibrary.execute_console_command(guest.get_world(), "Realm.TestAbilityScreenshot Factory", guest)
                ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0 if factory_art else 5.0)
            elif factory_art and phase == 18:
                if not part("Drone").is_visible() or part("Drone").get_editor_property("relative_location").z < 700:
                    return False
                assert abs(part("HatchL").get_editor_property("relative_location").y) > 200
                ue.SystemLibrary.execute_console_command(guest.get_world(), "Realm.TestAbilityScreenshot Load", guest)
                ue.log("GARDEN factory guest drone above hatch")
            elif factory_art and phase == 19:
                flyers = [u for u in units if u.actor_has_tag("FED_U09_Mesh")]
                if not flyers:
                    return False
                assert len(flyers) == 1 and not part("Drone").is_visible()
                hull = flyers[0].get_components_by_class(ue.StaticMeshComponent)[0]
                offset = hull.get_editor_property("relative_location").length()
                assert offset > 100, offset
                ue.log(f"GARDEN factory launch offset {offset:.2f}")
            elif factory_art and phase == 20:
                flyers = [u for u in units if u.actor_has_tag("FED_U09_Mesh")]
                assert len(flyers) == 1
                if flyers[0].get_components_by_class(ue.StaticMeshComponent)[0].get_editor_property("relative_location").length() > 1:
                    return False
                if abs(part("HatchL").get_editor_property("relative_location").y) > 90:
                    return False
                ue.SystemLibrary.execute_console_command(guest.get_world(), "Realm.TestAbilityScreenshot ScanEnd", guest)
                ue.log("GARDEN PIE passed, guest factory launch and host privacy")
                return True
            elif phase == 18:
                if not any(u.actor_has_tag("FED_U08_Mesh") for u in units):
                    return False
                elapsed = ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age
                assert 20 <= elapsed < 22, elapsed
                ue.log(f"GARDEN PIE passed, guest FED_U08 produced after facility orders in {elapsed:.2f}s")
                return True
        elif phase == 12:
            click(guest_civ + "_U07" if dash_test else "FED_U08")
        elif dash_test:
            walker = next((u for u in units if u.actor_has_tag(guest_civ + "_U07_Mesh")), None)
            if not walker:
                return False
            skill, reach, cooldown = {
                "ARC": ("闪电步", 6, 15),
                "TAI": ("御剑冲锋", 8, 20),
                "NGT": ("梦魇冲锋", 7, 19),
            }[guest_civ]

            def target(player, action):
                ue.SystemLibrary.execute_console_command(player.get_world(), "Realm.TestDashTarget " + action, player)
                if action != "Spawn":
                    return ue.SystemLibrary.get_console_variable_int_value("Realm.TestDashTargetHP")

            def samples():
                names = ("First", "Second") if night_dash else ("First",)
                return [tuple(target(player, name) for name in names) for player in (host, guest)]

            def preview(point):
                pixel = screen(point)
                command = f"Realm.TestDashAim {pixel.x:.3f} {pixel.y:.3f}"
                ue.SystemLibrary.execute_console_command(guest.get_world(), command, guest)

            def capture(stage):
                ue.SystemLibrary.execute_console_command(guest.get_world(), "Realm.TestAbilityScreenshot " + stage, guest)

            if phase == 13:
                original = walker.get_actor_location()
                select(original)
                message = guest.get_selection_message()
                assert skill in message and f"{reach} 米" in message and "Ctrl" in message, message
                card = ability_bar(guest)
                assert skill in card and f"冷却 {cooldown} 秒" in card and "同层" in card, card
                ue.log("GARDEN dash " + message)
                ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
                preview(original + ue.Vector(450, 0, 0))
            elif phase == 14:
                capture("Ready")
                preview(original + ue.Vector((reach + 2) * 100, 0, 0))
                if night_dash:
                    ue.GameplayStatics.set_global_time_dilation(host.get_world(), 0.5)
                    target(host, "Spawn")
            elif phase == 15 and night_dash:
                if -1 in samples()[1]:
                    return False
                capture("Far")
                preview(original + ue.Vector(450, 0, 0))
            elif phase == 15 or phase == 16 and night_dash:
                if night_dash:
                    capture("Occupied")
                    blocked = screen(original + ue.Vector(450, 0, 0))
                    assert not guest.cast_element_at(blocked), "Occupied dash sent to server"
                    feedback = guest.get_selection_message()
                    ue.log("GARDEN dash occupied " + feedback)
                    assert skill in feedback and "落点已被占用" in feedback, feedback
                    assert "落点已被占用" not in host.get_selection_message()
                    assert "冷却剩余" not in ability_bar(guest)
                else:
                    capture("Far")
                ue.SystemLibrary.execute_console_command(guest.get_world(), "Realm.TestDashAim", guest)
                # Outside the bay, then on the shore beyond the selected rider's dash limit.
                assert not guest.cast_element_at(ue.Vector2D(-100000, -100000))
                feedback = guest.get_selection_message()
                ue.log("GARDEN dash outside " + feedback)
                assert "同层地面" in feedback, feedback
                far = screen(original + ue.Vector((reach + 2) * 100, 0, 0))
                assert not guest.cast_element_at(far), guest.get_selection_message()
                feedback = guest.get_selection_message()
                ue.log("GARDEN dash range " + feedback)
                assert skill in feedback and f"{reach} 米内" in feedback, feedback
                assert "冷却剩余" not in ability_bar(guest)
                assert f"{reach} 米内" not in host.get_selection_message()
                # The engine deprojects whole pixels. Measure against the clicked ray on the flat shore.
                # Leave both units' collision radii clear beyond the second target.
                distance = 620 if night_dash else 450
                pixel = screen(original + ue.Vector(distance, 0, 0))
                origin, ray = ue.GameplayStatics.deproject_screen_to_world(guest, pixel)
                dash_goal = origin - ray * (origin.z / ray.z)
                aim = dash_goal - original
                ue.log(f"GARDEN dash aim dx={aim.x:.1f} dy={aim.y:.1f}")
                assert abs(aim.x - distance) < 50 and abs(aim.y) < 50, aim
                assert guest.cast_element_at(pixel)
                assert "落点已被占用" not in guest.get_selection_message()
            elif phase == (17 if night_dash else 16):
                message = guest.get_selection_message()
                if "冷却" not in message:
                    return False
                assert skill not in host.get_selection_message()
                if guest_civ == "TAI":
                    assert "双倍首击就绪" in message, message
                elif guest_civ == "NGT":
                    assert "首个敌军受到 45 伤害" in message, message
                preview(original)
            elif phase == (18 if night_dash else 17):
                capture("Cooling")
                ue.SystemLibrary.execute_console_command(guest.get_world(), "Realm.TestDashAim", guest)
                message = guest.get_selection_message()
                assert "冷却" in message, message
                delta = walker.get_actor_location() - original
                error = ue.MathLibrary.vector_distance(walker.get_actor_location(), dash_goal)
                assert error < 5, (delta, error)
                ue.log(f"GARDEN dash guest {guest_civ}_U07 dx={delta.x:.1f} dy={delta.y:.1f} error={error:.2f} " + message)
                if sword_dash:
                    ue.GameplayStatics.set_global_time_dilation(host.get_world(), 0.5)
                    target(host, "Spawn")
                elif night_dash:
                    hp = samples()
                    ue.log(f"GARDEN dash collision host/guest {hp}")
                    for first, second in hp:
                        # Separate fixed contact damage from ordinary 24-point attacks.
                        assert 45 <= 3000 - first <= 93 and (3000 - first - 45) % 24 == 0, hp
                        assert 3001 - second in (0, 24, 48), hp
                    assert hp[0] == hp[1], hp
                    ue.log(f"GARDEN PIE passed, guest NGT_U07 first contact only {hp}")
                    return True
                else:
                    ue.log("GARDEN PIE passed, guest ARC_U07 dash")
                    return True
            elif sword_dash and phase in (18, 19):
                hp = samples()
                expected = 2942 if phase == 18 else 2913
                if any(value == -1 or value > expected for value, in hp):
                    return False
                ue.log(f"GARDEN dash sword phase={phase} host/guest {hp}")
                assert hp == [(expected,), (expected,)], hp
                message = guest.get_selection_message()
                assert "御剑冲锋" in message and "双倍首击就绪" not in message, message
                if phase == 19:
                    ue.log("GARDEN PIE passed, guest TAI_U07 sword damage 58 then 29")
                    return True
        elif phase == 13:
            gun = next((u for u in units if u.actor_has_tag("FED_U08_Mesh")), None)
            if not gun:
                return False
            original = gun.get_actor_location()
            select(original)
            message = guest.get_selection_message()
            assert "对地 32 米" in message and "右键自身架炮" in message, message
            check_gun_pose(False)
            ue.log("GARDEN siege " + message.replace("\n", " "))
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
            guest.command_at(screen(original), False, False)
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 14:
            message = guest.get_selection_message()
            assert "展开中" in message and "无法移动" in message and "对地 32 米" in message, message
            ue.log("GARDEN siege " + message.replace("\n", " "))
        elif phase == 15:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 3.4:
                return False
            message = guest.get_selection_message()
            assert "已架稳" in message and "对地 40 米" in message and "冷却" in message, message
            check_gun_pose(True)
            ue.log("GARDEN siege " + message.replace("\n", " "))
        elif phase == 16:
            if "右键自身解除" not in guest.get_selection_message():
                return False
            guest.command_at(screen(original), False, False)
        elif phase == 17:
            message = guest.get_selection_message()
            assert "可移动" in message and "对地 32 米" in message and "冷却" in message, message
            ue.log("GARDEN siege " + message.replace("\n", " "))
            guest.command_at(screen(original + ue.Vector(1100, 0, 0)), False, False)
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 18:
            gun = next(u for u in units if u.actor_has_tag("FED_U08_Mesh"))
            if ue.MathLibrary.vector_distance(gun.get_actor_location(), original) < 200:
                assert ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 6, "Gun could not move"
                return False
            check_gun_pose(False)
            ue.log("GARDEN PIE passed, guest FED_U08 moved after release")
            return True
    elif salvo_test or nightfall_test:
        skill = "夜幕" if nightfall_test else "剑雨" if rain_test else "地毯轰炸"
        factory = guest_civ + ("_B07" if rain_test else "_B08")
        unit_id = guest_civ + ("_U08" if rain_test else "_U11")

        def check_cannon(idle):
            actor, = [u for u in units if u.actor_has_tag("TAI_U08_Mesh")]
            meshes = actor.get_components_by_class(ue.StaticMeshComponent)
            cases = [m for m in meshes if m.component_has_tag("SwordCannonCase")]
            swords = [m for m in meshes if m.component_has_tag("SwordCannonVolley")]
            assert len(cases) == len(swords) == 3
            assert sum(m.component_has_tag("SwordCannonWheel") for m in meshes) == 4
            host_actor, = [u for u in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmUnit)
                           if u.actor_has_tag("TAI_U08_Mesh") and (u.get_actor_location() - actor.get_actor_location()).length() < 1]
            assert host_actor.get_editor_property("hidden") and not host.observed_areas()
            if idle:
                assert all(abs(m.get_editor_property("relative_rotation").pitch) < 7 for m in cases)
                assert all(m.is_visible() and m.get_editor_property("relative_location").x < 425 for m in swords)
                return
            for bundle in swords:
                if bundle.is_visible() and bundle.get_editor_property("relative_location").x > 425:
                    y = bundle.get_attach_parent().get_editor_property("relative_location").y
                    slot = round(y / 63.7)
                    if slot not in cannon_launches:
                        cannon_launches.append(slot)
                        ue.log(f"GARDEN cannon guest launched {slot}, host hidden")

        if phase == 9:
            click("Age2")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 10:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 63 or guest.observed_balance() < 950:
                return False
            click(factory)
            assert guest.confirm_building(screen(home + ue.Vector(0, -2600, 0)))
        elif phase == 11:
            if len(buildings) < 6 or guest.observed_balance() < (750 if rain_test else 720):
                return False
            select(home + ue.Vector(0, -2600, 0))
        elif phase == 12:
            click(unit_id)
        elif phase == 13:
            source = next((u for u in units if u.actor_has_tag(unit_id + "_Mesh")), None)
            if not source:
                return False
            point = source.get_actor_location()
            select(point)
            message = guest.get_selection_message()
            if salvo_test:
                card = ability_bar(guest)
                ue.log("GARDEN salvo timing " + card.replace("\n", " "))
                assert "每隔 0.5 秒" in card and "无预警" in card, card
                assert ("同一落区" if rain_test else "沿直线") in card, card
                assert ("指定落区" if rain_test else "指定方向") in card, card
                pixel = screen(ue.Vector(point.x + (3500 if rain_test else 450), point.y, 0))
                ue.SystemLibrary.execute_console_command(guest.get_world(), f"Realm.TestDashAim {pixel.x:.3f} {pixel.y:.3f}", guest)
            assert skill in message and ("13 米" if nightfall_test else "32 米" if rain_test else "12 米") in message and "Ctrl" in message, message
            ue.log("GARDEN salvo " + message.replace("\n", " "))
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0 if nightfall_test else 0.5)
            if nightfall_test:
                assert guest.cast_element_at(screen(ue.Vector(point.x + 450, point.y, 0)))
                start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 14 and salvo_test:
            ue.SystemLibrary.execute_console_command(guest.get_world(), "Realm.TestAbilityScreenshot Salvo", guest)
            ue.SystemLibrary.execute_console_command(guest.get_world(), "Realm.TestDashAim", guest)
            point = next(u for u in units if u.actor_has_tag(unit_id + "_Mesh")).get_actor_location()
            if rain_test:
                outside = screen(ue.Vector(point.x + 3500, point.y, 0))
                assert not guest.cast_element_at(outside), "Out-of-range sword rain sent to server"
                feedback = guest.get_selection_message()
                ue.log("GARDEN rain range " + feedback)
                assert "剑雨" in feedback and "32 米内" in feedback, feedback
                assert "32 米内" not in host.get_selection_message()
                assert "冷却剩余" not in ability_bar(guest)
                if cannon_test:
                    check_cannon(True)
            assert guest.cast_element_at(screen(ue.Vector(point.x + 450, point.y, 0)))
            if rain_test:
                assert "请选择 32 米内" not in guest.get_selection_message()
                assert not host.observed_areas()
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == (14 if nightfall_test else 15):
            if not guest.observed_areas():
                assert ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 1.5, "Missing impact cue"
                return False
            message = guest.get_selection_message()
            assert skill in message and "冷却 " in message, message
            if nightfall_test:
                assert "30%" in message and "6 秒" in message, message
            assert guest.observed_areas() == 1 and host.observed_areas() == 0
            ue.log("GARDEN salvo guest=1 host=0 " + message.replace("\n", " "))
        elif phase == 15 and nightfall_test:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 5.1:
                return False
            assert guest.observed_areas() == 1 and host.observed_areas() == 0
            ue.log("GARDEN nightfall active after five seconds")
        elif phase == 16:
            if cannon_test:
                elapsed = ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age
                if elapsed < 1.8:
                    check_cannon(False)
                    return False
                assert cannon_launches == [-1, 0, 1], cannon_launches
                check_cannon(True)
                ue.log("GARDEN cannon guest reloaded, host hidden")
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < (6.5 if nightfall_test else 1.4):
                return False
            assert not guest.observed_areas() and not host.observed_areas()
            ue.log(f"GARDEN PIE passed, guest {skill} cues cleared")
            return True
    elif burst_test or direction_test:
        unit_tag = guest_civ + "_U11"
        skill_name = "龙息" if direction_test else "雷翼扑击"
        if phase == 9:
            click("Age2")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 10:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 63 or guest.observed_balance() < 950:
                return False
            click(guest_civ + "_B08")
            assert guest.confirm_building(screen(school_site("B08")))
        elif phase == 11:
            if len(buildings) < 6 or guest.observed_balance() < (685 if direction_test else 720):
                return False
            select(school_site("B08"))
        elif phase == 12:
            click(unit_tag)
        elif phase == 13:
            flyer = next((u for u in units if u.actor_has_tag(unit_tag + "_Mesh")), None)
            if not flyer:
                return False
            select(flyer.get_actor_location())
            message = guest.get_selection_message()
            assert skill_name in message, message
            ue.log("GARDEN burst " + message)
            point = flyer.get_actor_location()
            if direction_test:
                assert "10 米90° 扇形" in message and "120 伤害" in message and "Ctrl" in message, message
                card = ability_bar(guest)
                assert "龙息" in card and "指定方向" in card, card
                assert "龙息" not in ability_bar(host)
                ue.log("GARDEN direction " + card.replace("\n", " "))
                assert guest.cast_element_at(screen(ue.Vector(point.x + 450, point.y, 0)))
            else:
                assert "5 米" in message and "130 伤害" in message and "右键自身" in message, message
                guest.command_at(screen(point), False, False)
        elif phase in (14, 16):
            message = guest.get_selection_message()
            assert skill_name in message and "冷却 " in message, message
            ue.log("GARDEN burst " + message)
            if phase == 16:
                ue.log("GARDEN PIE passed, guest " + skill_name + " twice")
                return True
        elif phase == 15:
            if ("Ctrl" if direction_test else "右键自身") not in guest.get_selection_message():
                return False
            flyer = next(u for u in units if u.actor_has_tag(unit_tag + "_Mesh"))
            point = flyer.get_actor_location()
            if direction_test:
                ue.SystemLibrary.execute_console_command(guest.get_world(), "Realm.TestAbilityScreenshot Direction", guest)
                assert guest.cast_element_at(screen(ue.Vector(point.x, point.y + 450, 0)))
            else:
                guest.command_at(screen(point), False, False)
    elif field_test:
        timber = "-RealmTimberBeastPIE" in ue.SystemLibrary.get_command_line()

        def bear_pose(active):
            if "-RealmArmoredBearPIE" not in ue.SystemLibrary.get_command_line():
                return True
            actor, = [u for u in units if u.actor_has_tag("EMR_U06_Mesh")]
            meshes = actor.get_components_by_class(ue.StaticMeshComponent)
            assert sum(m.component_has_tag("ArmoredBearPaw") for m in meshes) == 4
            head, = [m for m in meshes if m.component_has_tag("ArmoredBearHead")]
            jaw, = [m for m in meshes if m.component_has_tag("ArmoredBearJaw")]
            pitch = head.get_editor_property("relative_rotation").pitch
            angle = jaw.get_editor_property("relative_rotation").pitch
            if not ((pitch > 25 and angle < -25) if active else (pitch < 0 and abs(angle) < 0.1)):
                return False
            other, = [u for u in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmUnit)
                      if u.actor_has_tag("EMR_U06_Mesh") and (u.get_actor_location() - actor.get_actor_location()).length() < 1]
            assert other.get_editor_property("hidden")
            assert all(abs(m.get_editor_property("relative_rotation").pitch) < 0.1
                       for m in other.get_components_by_class(ue.StaticMeshComponent) if m.component_has_tag("ArmoredBearJaw"))
            ue.log(f"GARDEN bear guest active={active} head={pitch:.1f} jaw={angle:.1f}, host hidden")
            return True

        if phase == 9:
            click("Age2")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 10:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 63 or guest.observed_balance() < 800:
                return False
            click("EMR_B07")
            assert guest.confirm_building(screen(home + ue.Vector(0, -2600, 0)))
        elif phase == 11:
            if len(buildings) < 6 or guest.observed_balance() < (680 if timber else 470):
                return False
            select(home + ue.Vector(0, -2600, 0))
        elif phase == 12:
            click("EMR_U08" if timber else "EMR_U06")
        elif timber and phase in (13, 14):
            beast = next((u for u in units if u.actor_has_tag("EMR_U08_Mesh")), None)
            if not beast:
                return False
            point = beast.get_actor_location()
            meshes = beast.get_components_by_class(ue.StaticMeshComponent)
            assert sum(m.component_has_tag("TimberBeastHoof") for m in meshes) == 4
            rock, = [m for m in meshes if m.component_has_tag("TimberBeastRock")]
            assert rock.is_visible()
            other, = [u for u in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmUnit)
                      if u.actor_has_tag("EMR_U08_Mesh")]
            assert other.get_editor_property("hidden")
            if phase == 13:
                select(point)
                message = guest.get_selection_message()
                assert "裂木弹" in message and "95" in message, message
                ue.log("GARDEN timber " + message)
                original = point
                ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
                guest.command_at(screen(point + ue.Vector(800, 0, 0)), False, False)
                start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
            else:
                elapsed = ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age
                arm, = [m for m in meshes if m.component_has_tag("TimberBeastArm")]
                pitch = arm.get_editor_property("relative_rotation").pitch
                height = max(m.get_editor_property("relative_location").z for m in meshes
                             if m.component_has_tag("TimberBeastHoof"))
                distance = (point - original).length()
                ue.log(f"GARDEN timber travel={distance:.1f} pitch={pitch:.2f} hoof={height:.1f}")
                if distance < 75 or height <= 152 or abs(pitch) >= 0.1:
                    assert elapsed < 3.5, (distance, height, pitch)
                    return False
                ue.log("GARDEN PIE passed, guest timber loaded and walking, host hidden")
                return True
        elif phase == 13:
            bear = next((u for u in units if u.actor_has_tag("EMR_U06_Mesh")), None)
            if not bear:
                return False
            select(bear.get_actor_location())
            message = guest.get_selection_message()
            assert "咆哮" in message and "6 米" in message and "15%" in message and "持续 6 秒" in message, message
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
            guest.command_at(screen(bear.get_actor_location()), False, False)
        elif phase == 14:
            message = guest.get_selection_message()
            assert "咆哮" in message and "剩余" in message, message
            if not bear_pose(True):
                return False
            ue.log("GARDEN field " + message)
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 15:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 6.2:
                return False
            message = guest.get_selection_message()
            assert "冷却" in message and "剩余" not in message, message
            if not bear_pose(False):
                return False
            ue.log("GARDEN field " + message)
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 5.0)
        elif phase == 16:
            if "右键自身" not in guest.get_selection_message():
                return False
            bear = next(u for u in units if u.actor_has_tag("EMR_U06_Mesh"))
            guest.command_at(screen(bear.get_actor_location()), False, False)
        elif phase == 17:
            message = guest.get_selection_message()
            assert "咆哮" in message and "剩余" in message, message
            if not bear_pose(True):
                return False
            ue.log("GARDEN PIE passed, guest " + message)
            return True
    elif mobile_test:
        def check_swordmaster(active):
            if "-RealmSwordmasterPIE" not in ue.SystemLibrary.get_command_line():
                return
            actor, = [u for u in units if u.actor_has_tag("TAI_U06_Mesh")]
            meshes = actor.get_components_by_class(ue.StaticMeshComponent)
            blades = [m for m in meshes if m.component_has_tag("SwordmasterBlade")]
            assert len(blades) == 5 and all(m.is_visible() for m in blades)
            pearl, = [m for m in meshes if m.component_has_tag("SwordmasterPearl")]
            assert pearl.is_visible() == active, active
            other, = [u for u in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmUnit)
                      if u.actor_has_tag("TAI_U06_Mesh") and (u.get_actor_location() - actor.get_actor_location()).length() < 1]
            assert other.get_editor_property("hidden")
            assert not any(m.is_visible() for m in other.get_components_by_class(ue.StaticMeshComponent)
                           if m.component_has_tag("SwordmasterPearl"))
            ue.log(f"GARDEN swordmaster five blades, guest pearl={active}, host hidden")

        if phase == 9:
            click("Age2")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 10:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 63 or guest.observed_balance() < 800:
                return False
            click("TAI_B07")
            assert guest.confirm_building(screen(home + ue.Vector(0, -2600, 0)))
        elif phase == 11:
            if len(buildings) < 6 or guest.observed_balance() < 515:
                return False
            select(home + ue.Vector(0, -2600, 0))
        elif phase == 12:
            click("TAI_U06")
        elif phase == 13:
            fighter = next((u for u in units if u.actor_has_tag("TAI_U06_Mesh")), None)
            if not fighter:
                return False
            select(fighter.get_actor_location())
            message = guest.get_selection_message()
            assert "金丹护体" in message and "180 点护盾" in message and "持续 6 秒" in message, message
            check_swordmaster(False)
            assert "修为" in message and "闭关" in message and "突破" in message, message
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
            guest.command_at(screen(fighter.get_actor_location()), False, False)
        elif phase == 14:
            message = guest.get_selection_message()
            assert "护盾 180/180" in message and "剩余" in message, message
            assert "修为" in message and "闭关" in message, message
            check_swordmaster(True)
            ue.log("GARDEN mobile " + message.replace("\n", " / "))
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 15:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 6.2:
                return False
            message = guest.get_selection_message()
            assert "冷却" in message and "180/180" not in message, message
            check_swordmaster(False)
            ue.log("GARDEN mobile " + message)
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 5.0)
        elif phase == 16:
            if "右键自身" not in guest.get_selection_message():
                return False
            fighter = next(u for u in units if u.actor_has_tag("TAI_U06_Mesh"))
            guest.command_at(screen(fighter.get_actor_location()), False, False)
        elif phase == 17:
            message = guest.get_selection_message()
            assert "护盾 180/180" in message and "剩余" in message, message
            check_swordmaster(True)
            ue.log("GARDEN PIE passed, guest " + message)
            return True
    elif dragon_test:
        if phase == 9:
            click("Age2")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 10:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 63 or guest.observed_balance() < 800:
                return False
            click("NGT_B07")
            assert guest.confirm_building(screen(home + ue.Vector(0, -2600, 0)))
        elif phase == 11:
            if len(buildings) < 6 or guest.observed_balance() < 1800:
                return False
            select(home + ue.Vector(-1900, 900, 0))
        elif phase == 12:
            click("Age3")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 13:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 93 or guest.observed_balance() < 1600:
                return False
            click("NGT_B11")
            assert guest.confirm_building(screen(home + ue.Vector(1800, 1400, 0)))
        elif phase == 14:
            if len(buildings) < 7 or guest.observed_balance() < 2200:
                return False
            click("NGT_B12")
            assert guest.confirm_building(screen(home + ue.Vector(-2800, -200, 0)))
        elif phase == 15:
            if len(buildings) < 8 or guest.observed_balance() < 2520:
                return False
            select(home + ue.Vector(1800, 1400, 0))
        elif phase == 16:
            click("NGT_U15")
        elif phase == 17:
            dragon = next((u for u in units if u.actor_has_tag("NGT_U15_Mesh")), None)
            if not dragon:
                return False
            point = dragon.get_actor_location()
            select(point)
            message = guest.get_selection_message()
            assert "骨龙吐息" in message and "地空 185" in message and "14 米" in message and "Ctrl" in message, message
            ue.log("GARDEN dragon " + message)
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
            assert guest.cast_element_at(screen(ue.Vector(point.x + 500, point.y, 0)))
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 18:
            if not guest.observed_areas():
                assert ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 2, "Missing ash"
                return False
            message = guest.get_selection_message()
            assert "骨龙吐息" in message and "冷却 " in message, message
            assert guest.observed_areas() == 1 and host.observed_areas() == 0
            ue.log("GARDEN dragon guest=1 host=0 " + message)
        elif phase == 19:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 4.0:
                return False
            assert guest.observed_areas() == 1 and not host.observed_areas()
        elif phase == 20:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 5.6:
                return False
            assert not guest.observed_areas() and not host.observed_areas()
            ue.log("GARDEN PIE passed, guest 骨龙吐息 ash cleared")
            return True
    elif ultimate_test:
        if phase == 9:
            click("ARC_T10")
            click("Age2")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 10:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 83 or guest.observed_balance() < 1350:
                return False
            click("ARC_T11")
            click("ARC_B07")
            assert guest.confirm_building(screen(home + ue.Vector(0, -2600, 0)))
        elif phase == 11:
            if len(buildings) < 6 or guest.observed_studies() != 2 or guest.observed_balance() < 1800:
                return False
            select(home + ue.Vector(-1900, 900, 0))
        elif phase == 12:
            click("Age3")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 13:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 93 or guest.observed_balance() < 950:
                return False
            click("ARC_T12")
        elif phase == 14:
            if guest.observed_studies() != 3 or guest.observed_balance() < 1600:
                return False
            click("ARC_B11")
            assert guest.confirm_building(screen(home + ue.Vector(1800, 1400, 0)))
        elif phase == 15:
            if len(buildings) < 7 or guest.observed_balance() < 2200:
                return False
            click("ARC_B12")
            assert guest.confirm_building(screen(home + ue.Vector(-2800, -200, 0)))
        elif phase == 16:
            if len(buildings) < 8:
                return False
            select(home + ue.Vector(-2800, -200, 0))
            message = guest.get_selection_message()
            assert "群星陨落" in message and "充能剩余" in message, message
            ue.log("GARDEN ultimate " + message)
        elif phase == 17:
            if "已就绪" not in guest.get_selection_message():
                return False
            assert host.observed_areas() == guest.observed_areas() == 0
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
            assert guest.cast_element_at(screen(home))
        elif phase == 18:
            if host.observed_areas() != 1 or guest.observed_areas() != 1:
                return False
            assert "充能剩余" in guest.get_selection_message(), guest.get_selection_message()
            assert host.observed_studies() == 0
            card = ability_bar(guest)
            assert "半径 12 米" in card and "6 批，每批 320" in card and "每座核心上限 25%" in card, card
            assert "敌方预警 8 秒" in card and not ability_bar(host), card
            ue.log("GARDEN stars " + card.replace("\n", " "))
            for player in (host, guest):
                ue.SystemLibrary.execute_console_command(player.get_world(), "Realm.TestAbilityScreenshot Meteor", player)
            ue.log("GARDEN public warning visible to host and guest")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 19:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 10:
                return False
            assert host.observed_areas() == guest.observed_areas() == 1
        elif phase == 20:
            if host.observed_areas() or guest.observed_areas():
                return False
            ue.log("GARDEN PIE passed, public warning cleared after meteor batches")
            return True
    elif rune_test:
        def inspect_golem(actor, lit, closed):
            if not golem_test:
                return
            meshes = actor.get_components_by_class(ue.StaticMeshComponent)
            plates = sorted(m.get_editor_property("relative_location").y for m in meshes if m.component_has_tag("GolemPlate"))
            assert len(plates) == 2 and abs(plates[1] - plates[0] - (108 if closed else 166)) < 1, plates
            assert [m.is_visible() for m in meshes if m.component_has_tag("GolemSeal")] == [lit]
            assert sum(m.component_has_tag("GolemFist") for m in meshes) == 2
            other = next(u for u in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmUnit)
                         if u.actor_has_tag("ARC_U06_Mesh") and (u.get_actor_location() - actor.get_actor_location()).length() < 1)
            assert other.get_editor_property("hidden")
            assert not any(m.is_visible() for m in other.get_components_by_class(ue.StaticMeshComponent)
                           if m.component_has_tag("GolemSeal"))
            ue.log(f"GARDEN golem guest lit {lit} plates {plates}, host hidden")

        if phase == 9:
            click("ARC_T04")
            click("Age2")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 10:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 83 or guest.observed_balance() < 800:
                return False
            click("ARC_B07")
            assert guest.confirm_building(screen(school_site("B07")))
        elif phase == 11:
            if len(buildings) < 6 or guest.observed_balance() < (645 if pyromancer_test else 445):
                return False
            select(school_site("B07"))
        elif phase == 12:
            click("ARC_U08" if pyromancer_test else "ARC_U06")
        elif pyromancer_test:
            mage = next((u for u in units if u.actor_has_tag("ARC_U08_Mesh")), None)
            if not mage:
                return False
            meshes = mage.get_components_by_class(ue.StaticMeshComponent)
            core = next(m for m in meshes if m.component_has_tag("PyreCore"))
            sleeves = [m.get_editor_property("relative_rotation").pitch for m in meshes if m.component_has_tag("PyreSleeve")]
            assert len(sleeves) == 2 and sum(m.component_has_tag("PyreDais") for m in meshes) == 2
            height = core.get_editor_property("relative_location").z
            other = next(u for u in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmUnit)
                         if u.actor_has_tag("ARC_U08_Mesh") and (u.get_actor_location() - mage.get_actor_location()).length() < 1)
            assert other.get_editor_property("hidden")
            if phase == 13:
                ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
                select(mage.get_actor_location())
                assert "陨火" in guest.get_selection_message(), guest.get_selection_message()
            elif phase == 14:
                assert 380 < height < 410
                assert guest.cast_element_at(screen(mage.get_actor_location() + ue.Vector(600, 0, 0)))
                start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
            else:
                elapsed = ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age
                assert elapsed < 3, (phase, elapsed, height, sleeves, guest.get_selection_message())
                if phase == 15 and not (min(sleeves) > 12 and height > 414):
                    return False
                if phase == 16 and not (max(sleeves) < -12 and height > 550):
                    return False
                if phase == 17 and elapsed < 1.2:
                    return False
                ue.log(f"GARDEN pyromancer {phase} height {height:.1f} pitch {sleeves[0]:.1f} host hidden")
                if phase == 17:
                    assert 380 < height < 410 and max(map(abs, sleeves)) < 1
                    assert abs(core.get_editor_property("relative_location").x - 99) < .1
                    assert "冷却" in guest.get_selection_message(), guest.get_selection_message()
                    ue.log("GARDEN PIE passed, guest ARC_U08 casts and recovers under fog")
                    return True
        elif phase == 13:
            golem = next((u for u in units if u.actor_has_tag("ARC_U06_Mesh")), None)
            if not golem:
                return False
            soldier_name = golem.get_name()
            inspect_golem(golem, False, False)
            select(golem.get_actor_location())
            assert "受击后减伤 5 秒" in guest.get_selection_message(), guest.get_selection_message()
            assert "首次受击后 5 秒内减伤 20%" in ability_bar(guest), ability_bar(guest)
            select(school_site("B06"))
        elif phase == 14:
            if guest.observed_balance() < 550:
                return False
            click("ARC_T05")
        elif phase == 15:
            if guest.observed_studies() != 2:
                return False
            golem = next(u for u in units if u.get_name() == soldier_name)
            select(golem.get_actor_location())
            assert "受击后减伤 7 秒" in guest.get_selection_message(), guest.get_selection_message()
            assert "首次受击后 7 秒内减伤 20%" in ability_bar(guest), ability_bar(guest)
            ue.log("GARDEN rune card " + ability_bar(guest).replace("\n", " "))
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
            guest.command_at(screen(golem.get_actor_location()), False, False)
        elif phase == 16:
            assert "等待首次受击" in guest.get_selection_message(), guest.get_selection_message()
            inspect_golem(next(u for u in units if u.get_name() == soldier_name), True, False)
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestRuneArmor", host)
        elif phase == 17:
            message = guest.get_selection_message()
            assert "513/558" in message and "减伤 20%" in message, message
            inspect_golem(next(u for u in units if u.get_name() == soldier_name), True, True)
            ue.log("GARDEN rune " + message)
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 18:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 7.2:
                return False
            inspect_golem(next(u for u in units if u.get_name() == soldier_name), False, False)
            assert "冷却" in guest.get_selection_message(), guest.get_selection_message()
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 5.0)
            select(school_site("B06"))
        elif phase == 19:
            if guest.observed_balance() < 1800:
                return False
            click("Age3")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 20:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 93 or guest.observed_balance() < 950:
                return False
            click("ARC_T06")
        elif phase == 21:
            if guest.observed_studies() != 3 or guest.observed_balance() < 1600:
                return False
            click("ARC_B11")
            assert guest.confirm_building(screen(school_site("B11")))
        elif phase == 22:
            if len(buildings) < 7 or guest.observed_balance() < 705:
                return False
            select(school_site("B11"))
        elif phase == 23:
            click("ARC_U13")
        elif phase == 24:
            mage = next((u for u in units if u.actor_has_tag("ARC_U13_Mesh")), None)
            if not mage:
                return False
            select(mage.get_actor_location())
            assert "禁锢半径 8 米" in guest.get_selection_message(), guest.get_selection_message()
            assert "半径 8 米内敌方地面单位定身 2 秒" in ability_bar(guest), ability_bar(guest)
            ue.log("GARDEN bind card " + ability_bar(guest).replace("\n", " "))
            assert guest.cast_element_at(screen(mage.get_actor_location()))
        elif phase == 25:
            assert "冷却" in guest.get_selection_message(), guest.get_selection_message()
            assert host.observed_studies() == 0
            ue.log("GARDEN PIE passed, guest ARC_U06 558 to 513, seven second runes and eight metre binding")
            return True
    elif night_test:
        def check_guard_pose(active):
            for player in (guest, host):
                knight_actor, = [u for u in ue.GameplayStatics.get_all_actors_of_class(player.get_world(), ue.RealmUnit)
                                 if u.actor_has_tag("NGT_U06_Mesh")]
                hidden = knight_actor.get_editor_property("hidden")
                assert hidden == (player == host), (phase, player, hidden)
                pieces = knight_actor.get_components_by_class(ue.StaticMeshComponent)
                shield, = [m for m in pieces if m.component_has_tag("BlackKnightShield")]
                ribs = [m for m in pieces if m.component_has_tag("BlackKnightRib")]
                assert len(ribs) == 6
                yaw = shield.get_editor_property("relative_rotation").yaw
                spread = [abs(m.get_editor_property("relative_rotation").yaw) for m in ribs]
                if active and player == guest:
                    assert yaw > 35 and min(spread) > 40, (yaw, spread)
                else:
                    assert abs(yaw) < 1 and max(spread) < 1, (yaw, spread)
                ue.log(f"GARDEN knight phase={phase} hidden={hidden} shield={yaw:.1f} ribs={max(spread):.1f}")

        if phase == 9:
            click("NGT_T04")
            click("Age2")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 10:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 83 or guest.observed_balance() < 800:
                return False
            assert guest.observed_studies() == 1
            click("NGT_B07")
            assert guest.confirm_building(screen(home + ue.Vector(0, -2600, 0)))
        elif phase == 11:
            if len(buildings) < 6 or guest.observed_balance() < 425:
                return False
            select(home + ue.Vector(0, -2600, 0))
        elif phase == 12:
            click("NGT_U06")
        elif phase == 13:
            knight = next((u for u in units if u.actor_has_tag("NGT_U06_Mesh")), None)
            if not knight:
                return False
            soldier_name = knight.get_name()
            if knight_test:
                check_guard_pose(False)
            select(knight.get_actor_location())
            assert "160 点护盾" in guest.get_selection_message(), guest.get_selection_message()
            guest.command_at(screen(knight.get_actor_location()), False, False)
        elif phase == 14:
            assert "护盾 160/160" in guest.get_selection_message(), guest.get_selection_message()
            ue.log("GARDEN guard " + guest.get_selection_message())
            select(home + ue.Vector(-1900, 900, 0))
        elif phase == 15:
            if guest.observed_balance() < 550:
                return False
            click("NGT_T05")
        elif phase == 16:
            if guest.observed_studies() != 2:
                return False
            knight = next(u for u in units if u.get_name() == soldier_name)
            select(knight.get_actor_location())
            assert "225 点护盾" in guest.get_selection_message(), guest.get_selection_message()
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
            guest.command_at(screen(knight.get_actor_location()), False, False)
        elif phase == 17:
            assert "护盾 225/225" in guest.get_selection_message(), guest.get_selection_message()
            ue.log("GARDEN guard " + guest.get_selection_message())
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 18:
            elapsed = ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age
            if elapsed < 7.5:
                if knight_test and 1 < elapsed < 5:
                    check_guard_pose(True)
                return False
            if knight_test:
                check_guard_pose(False)
            assert "黑甲守护冷却" in guest.get_selection_message(), guest.get_selection_message()
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 5.0)
            select(home + ue.Vector(-1900, 900, 0))
        elif phase == 19:
            if guest.observed_balance() < 1800:
                return False
            click("Age3")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 20:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 93 or guest.observed_balance() < 950:
                return False
            click("NGT_T06")
        elif phase == 21:
            if guest.observed_studies() != 3:
                return False
            assert host.observed_studies() == 0
            ue.log("GARDEN PIE passed, guest NGT_U06 shield 160 to 225 and cooldown, three military studies")
            return True
    elif beast_test:
        if phase == 9:
            click("EMR_T04")
            click("Age2")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 10:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 83 or guest.observed_balance() < 800:
                return False
            assert guest.observed_studies() == 1
            click("EMR_B07")
            assert guest.confirm_building(screen(home + ue.Vector(0, -2600, 0)))
        elif phase == 11:
            if len(buildings) < 6 or guest.observed_balance() < 290:
                return False
            select(home + ue.Vector(0, -2600, 0))
        elif phase == 12:
            click("EMR_U07")
        elif phase == 13:
            rider = next((u for u in units if u.actor_has_tag("EMR_U07_Mesh")), None)
            if not rider:
                return False
            soldier_name = rider.get_name()
            select(rider.get_actor_location())
            assert "奔袭间隔 22 秒" in guest.get_selection_message(), guest.get_selection_message()
            guest.command_at(screen(rider.get_actor_location()), False, False)
        elif phase == 14:
            message = guest.get_selection_message()
            assert "加速 30%" in message and "首击待发 +35" in message, message
            ue.log("GARDEN rider " + message)
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 15:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 6.2:
                return False
            message = guest.get_selection_message()
            assert "加速" not in message and "首击待发 +35" in message and "冷却" in message, message
            ue.log("GARDEN rider " + message)
            select(home + ue.Vector(-1900, 900, 0))
        elif phase == 16:
            if guest.observed_balance() < 550:
                return False
            click("EMR_T05")
        elif phase == 17:
            if guest.observed_studies() != 2:
                return False
            rider = next(u for u in units if u.get_name() == soldier_name)
            select(rider.get_actor_location())
            message = guest.get_selection_message()
            assert "奔袭间隔 16 秒" in message and "右键自身" in message, message
            ue.log("GARDEN rider " + message)
            select(home + ue.Vector(-1900, 900, 0))
        elif phase == 18:
            if guest.observed_balance() < 1800:
                return False
            click("Age3")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 19:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 93 or guest.observed_balance() < 950:
                return False
            click("EMR_T06")
        elif phase == 20:
            if guest.observed_studies() != 3 or guest.observed_balance() < 1600:
                return False
            click("EMR_B11")
            assert guest.confirm_building(screen(home + ue.Vector(1800, 1400, 0)))
        elif phase == 21:
            if len(buildings) < 7 or guest.observed_balance() < 1150:
                return False
            select(home + ue.Vector(1800, 1400, 0))
        elif phase == 22:
            click("EMR_U14")
        elif phase == 23:
            mammoth = next((u for u in units if u.actor_has_tag("EMR_U14_Mesh")), None)
            if not mammoth:
                return False
            select(mammoth.get_actor_location())
            assert "践踏半径 8 米" in guest.get_selection_message(), guest.get_selection_message()
            guest.command_at(screen(mammoth.get_actor_location()), False, False)
        elif phase == 24:
            message = guest.get_selection_message()
            assert "践踏半径 8 米" in message and "冷却" in message, message
            assert host.observed_studies() == 0
            ue.log("GARDEN PIE passed, guest " + message)
            return True
    elif cargo_test:
        camp = home + ue.Vector(-1400, -1400, 0)
        staging = home + ue.Vector(-720, -1300, 0)
        if camp_test and 14 <= phase <= 18:
            carrier = next(u for u in units if u.get_name() == soldier_name)
            server_carrier = next(u for u in ue.GameplayStatics.get_all_actors_of_class(host.get_world(), ue.RealmUnit)
                                  if u.actor_has_tag("EMR_U09_Mesh") and (u.get_actor_location() - staging).length() < 200) if phase > 14 else None

            def camp_part(actor, tag):
                parts = [p for p in actor.get_components_by_class(ue.StaticMeshComponent)
                         if p.component_has_tag("Camp" + tag)]
                assert len(parts) == 1, tag
                return parts[0]

            shops = [b for b in buildings if b.actor_has_tag("EMR_B03_Mesh")]
            if server_carrier:
                for tag in ("Deck", "RopeL", "RopeR", "Curtain", "CurtainFront", "Hem", "HemFront", "TieL", "TieR"):
                    assert not camp_part(server_carrier, tag).is_visible(), tag
            loaded = camp_part(carrier, "Deck").is_visible()
            assert len(shops) + int(loaded) == 1, (phase, len(shops), loaded)
        if phase == 9:
            click("EMR_T10" if camp_test else "EMR_T07")
            click("Age2")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 10:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 83 or guest.observed_balance() < 1400:
                return False
            assert guest.observed_studies() == 1
            click("EMR_T11" if camp_test else "EMR_T08")
            click("EMR_B07")
            assert guest.confirm_building(screen(home + ue.Vector(0, -2600, 0)))
        elif phase == 11:
            if len(buildings) < 6 or guest.observed_balance() < 350 or guest.observed_studies() != 2:
                return False
            if camp_test:
                select(home + ue.Vector(1400, -1400, 0))
                card = ability_bar(guest)
                assert "半径 12 米" in card and "重叠" in card, card
                ue.log("GARDEN spring " + card.replace("\n", " "))
                pools = [b for b in buildings if b.actor_has_tag("EMR_B04_Mesh")]
                assert pools, "Guest spring missing"
                for pool in pools:
                    parts = pool.get_components_by_class(ue.StaticMeshComponent)
                    for tag in ("SpringRoots", "SpringWater", "SpringSpouts", "SpringCorolla", "SpringRipple"):
                        assert sum(1 for part in parts if part.component_has_tag(tag) and part.is_visible()) == 1, tag
                ue.log("GARDEN guest spring roots, flow and blossom active")
            select(home + ue.Vector(0, -2600, 0))
        elif phase == 12:
            click("EMR_U09")
        elif phase == 13:
            beast = next((u for u in units if u.actor_has_tag("EMR_U09_Mesh")), None)
            if not beast:
                return False
            soldier_name = beast.get_name()
            select(beast.get_actor_location())
            # Use a ground order to avoid picking the workshop from the oblique camera.
            guest.command_at(screen(staging), False, True)
        elif phase == 14:
            beast = next(u for u in units if u.get_name() == soldier_name)
            if ue.MathLibrary.vector_distance(beast.get_actor_location(), staging) > 100:
                return False
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
            assert "护盾" not in guest.get_selection_message()
            if camp_test:
                card = ability_bar(guest)
                assert "装卸各 4 秒" in card and "9 米" in card and "停产" in card, card
                ue.log("GARDEN camp " + card.replace("\n", " "))
                assert not loaded and camp_part(shops[0], "Canvas").is_visible()
                start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
            guest.command_at(screen(camp), False, False)
        elif phase == 15:
            assert "装载中" in guest.get_selection_message(), guest.get_selection_message()
            if camp_test:
                if not camp_part(carrier, "RopeL").is_visible():
                    return False
                assert camp_part(carrier, "RopeR").is_visible() and not loaded
                assert not camp_part(shops[0], "Canvas").is_visible()
                ue.log("GARDEN camp guest hoist and host privacy")
            assert "护盾" not in guest.get_selection_message()
        elif phase == 16:
            if "已装载工坊" not in guest.get_selection_message():
                return False
            if camp_test:
                now = ue.GameplayStatics.get_time_seconds(host.get_world())
                assert 3.9 <= now - start_age < 5.5, now - start_age
                assert "护盾" not in guest.get_selection_message()
                ue.log(f"GARDEN packed in {now - start_age:.2f}s")
                assert loaded and not camp_part(carrier, "RopeL").is_visible()
                start_age = now
            else:
                assert "护盾 200/200" in guest.get_selection_message(), guest.get_selection_message()
            assert guest.deploy_workshop(screen(camp))
        elif phase == 17:
            assert "扎营中" in guest.get_selection_message(), guest.get_selection_message()
            if camp_test:
                assert "护盾" not in guest.get_selection_message()
                ue.SystemLibrary.execute_console_command(guest.get_world(), "Realm.TestAbilityScreenshot Camp", guest)
                assert loaded
            else:
                assert "护盾 200/200" in guest.get_selection_message(), guest.get_selection_message()
        elif phase == 18:
            if "右键己方兽背工坊" not in guest.get_selection_message():
                return False
            assert "护盾" not in guest.get_selection_message()
            assert host.observed_studies() == 0
            if camp_test:
                elapsed = ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age
                assert 3.9 <= elapsed < 5.5, elapsed
                assert not loaded and camp_part(shops[0], "Canvas").is_visible()
                assert camp_part(shops[0], "Frame").get_editor_property("relative_scale3d").z > .99
                assert camp_part(shops[0], "CurtainFront").is_visible()
                ue.log("GARDEN guest workshop upright on handoff")
                ue.log(f"GARDEN PIE passed, 12 m spring and guest workshop deployed in {elapsed:.2f}s")
                return True
            ue.log("GARDEN guest EMR_U09 packing, loaded, deploying and unloaded with shield 0/200/200/0")
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 5.0)
            click("EMR_B09")
            assert guest.confirm_building(screen(home + ue.Vector(1800, 1400, 0)))
        elif phase == 19:
            if len(buildings) < 7 or guest.observed_balance() < 1800:
                return False
            select(home + ue.Vector(1800, 1400, 0))
            assert "视野 12 米" in guest.get_selection_message(), guest.get_selection_message()
            select(home + ue.Vector(-1900, 900, 0))
        elif phase == 20:
            click("Age3")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 21:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 93 or guest.observed_balance() < 950:
                return False
            click("EMR_T09")
        elif phase == 22:
            if guest.observed_studies() != 3:
                return False
            select(home + ue.Vector(1800, 1400, 0))
            assert "视野 17 米" in guest.get_selection_message(), guest.get_selection_message()
            assert "反隐 5 米" in guest.get_selection_message(), guest.get_selection_message()
            assert host.observed_studies() == 0
            ue.log("GARDEN PIE passed, guest EMR_U09 cargo shield and EMR_B09 17 m sight with 5 m detection")
            return True
    elif root_test:
        if phase == 9:
            click("EMR_U04")
        elif phase == 10:
            guard = next((u for u in units if u.actor_has_tag("EMR_U04_Mesh")), None)
            if not guard:
                return False
            soldier_name = guard.get_name()
            select(guard.get_actor_location())
            assert "扎根减伤 35%" in guest.get_selection_message(), guest.get_selection_message()
            assert "131/131" in guest.get_selection_message() and "对地 16 米" in guest.get_selection_message()
            select(home + ue.Vector(-1900, 900, 0))
        elif phase == 11:
            click("EMR_T07")
        elif phase == 12:
            if guest.observed_studies() != 1:
                return False
            guard = next(u for u in units if u.get_name() == soldier_name)
            original = guard.get_actor_location()
            select(original)
            assert "扎根减伤 45%" in guest.get_selection_message(), guest.get_selection_message()
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
            guest.command_at(screen(original), False, False)
        elif phase == 13:
            assert "扎根中" in guest.get_selection_message(), guest.get_selection_message()
            guest.command_at(screen(home + ue.Vector(-800, -2500, 0)), False, False)
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 14:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 4.0:
                return False
            guard = next(u for u in units if u.get_name() == soldier_name)
            assert "扎根中" in guest.get_selection_message(), guest.get_selection_message()
            assert ue.MathLibrary.vector_distance(original, guard.get_actor_location()) < 1.0
        elif phase == 15:
            guard = next(u for u in units if u.get_name() == soldier_name)
            if ue.MathLibrary.vector_distance(original, guard.get_actor_location()) < 100.0:
                return False
            assert "扎根冷却" in guest.get_selection_message(), guest.get_selection_message()
            assert host.observed_studies() == 0
            ue.log("GARDEN PIE passed, guest EMR_U04 rooted 35 to 45 percent, queued movement resumes")
            return True
    elif wind_test:
        if phase == 9:
            click("EMR_U03")
        elif phase == 10:
            archer = next((u for u in units if u.actor_has_tag("EMR_U03_Mesh")), None)
            if not archer:
                return False
            soldier_name = archer.get_name()
            select(archer.get_actor_location())
            assert "对地 12 米" in guest.get_selection_message(), guest.get_selection_message()
            select(home + ue.Vector(-1900, 900, 0))
        elif phase == 11:
            click("EMR_T04")
        elif phase == 12:
            if guest.observed_studies() != 1:
                return False
            archer = next(u for u in units if u.get_name() == soldier_name)
            select(archer.get_actor_location())
            assert "对地 12 米" in guest.get_selection_message(), guest.get_selection_message()
            layout = ue.load_asset("/Game/Data/Maps/DA_BAY_5")
            starts = layout.get_editor_property("starts")
            index = min(range(len(starts)), key=lambda i: ue.MathLibrary.vector_distance(starts[i], home))
            assert ue.MathLibrary.vector_distance(starts[index], home) < 1.0
            expansion = layout.get_editor_property("expansions")[index]
            factor = 6600.0 / ue.MathLibrary.vector_distance(expansion, home)
            forest = home + (expansion - home) * factor
            guest.command_at(screen(forest), False, False)
        elif phase == 13:
            if "对地 15 米" not in guest.get_selection_message():
                return False
            guest.command_at(screen(home + ue.Vector(-800, -2500, 0)), False, False)
        elif phase == 14:
            if "对地 12 米" not in guest.get_selection_message():
                return False
            assert host.observed_studies() == 0
            ue.log("GARDEN PIE passed, guest EMR_U03 range 12 to 15 in woodland and 12 outside")
            return True
    elif barrier_test:
        if phase == 9:
            click("ARC_U03")
        elif phase == 10:
            mage = next((u for u in units if u.actor_has_tag("ARC_U03_Mesh")), None)
            if not mage:
                return False
            soldier_name = mage.get_name()
            select(mage.get_actor_location())
            assert "护盾" not in guest.get_selection_message()
            select(home + ue.Vector(-1900, 900, 0))
        elif phase == 11:
            click("ARC_T07")
        elif phase == 12:
            if guest.observed_studies() != 1:
                return False
            mage = next(u for u in units if u.get_name() == soldier_name)
            select(mage.get_actor_location())
            assert "护盾 25/25" in guest.get_selection_message(), guest.get_selection_message()
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestPatient Barrier", host)
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 13:
            assert "护盾 15/25" in guest.get_selection_message(), guest.get_selection_message()
        elif phase == 14:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 10.3:
                return False
            assert "护盾 25/25" in guest.get_selection_message(), guest.get_selection_message()
            assert host.observed_studies() == 0
            ue.log("GARDEN PIE passed, guest ARC_U03 shield 25 to 15 to 25 after ten seconds")
            return True
    elif weapons_test:
        if phase == 9:
            click("FED_T04")
            click("Age2")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 10:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 83 or guest.observed_balance() < 1500:
                return False
            assert guest.observed_studies() == 1
            click("FED_T05")
            click("FED_B08")
            assert guest.confirm_building(screen(home + ue.Vector(1800, 1400, 0)))
        elif phase == 11:
            if len(buildings) < 6 or guest.observed_balance() < 720:
                return False
            select(home + ue.Vector(1800, 1400, 0))
        elif phase == 12:
            click("FED_U11")
        elif phase == 13:
            bomber = next((u for u in units if u.actor_has_tag("FED_U11_Mesh")), None)
            if not bomber or guest.observed_balance() < 800:
                return False
            plane_name = bomber.get_name()
            select(bomber.get_actor_location())
            assert "对地 13 米" in guest.get_selection_message(), guest.get_selection_message()
            click("FED_B07")
            assert guest.confirm_building(screen(home + ue.Vector(0, -2600, 0)))
        elif phase == 14:
            if len(buildings) < 7 or guest.observed_balance() < 1800:
                return False
            select(home + ue.Vector(-1900, 900, 0))
        elif phase == 15:
            assert guest.observed_studies() == 2
            click("Age3")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 16:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 93 or guest.observed_balance() < 950:
                return False
            click("FED_T06")
        elif phase == 17:
            if guest.observed_studies() != 3:
                return False
            bomber = next(u for u in units if u.get_name() == plane_name)
            select(bomber.get_actor_location())
            assert "对地 16 米" in guest.get_selection_message(), guest.get_selection_message()
            assert host.observed_studies() == 0
            ue.log("GARDEN PIE passed, guest FED_U11 range 13m to 16m after three military studies")
            return True
    elif health_test:
        if phase == 9:
            click("NGT_U03")
        elif phase == 10:
            soldier = next((u for u in units if u.actor_has_tag("NGT_U03_Mesh")), None)
            if not soldier:
                return False
            soldier_name = soldier.get_name()
            select(soldier.get_actor_location())
            assert "123/123" in guest.get_selection_message(), guest.get_selection_message()
            select(home + ue.Vector(1400, -1400, 0))
            assert "950/950" in guest.get_selection_message(), guest.get_selection_message()
            select(home + ue.Vector(-1900, 900, 0))
        elif phase == 11:
            click("NGT_T07")
            click("Age2")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 12:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 83:
                return False
            assert guest.observed_studies() == 1 and host.observed_studies() == 0
            click("NGT_T08")
        elif phase == 13:
            if guest.observed_studies() != 2:
                return False
            soldier = next(u for u in units if u.get_name() == soldier_name)
            select(soldier.get_actor_location())
            assert "141/141" in guest.get_selection_message(), guest.get_selection_message()
            assert host.observed_studies() == 0
            select(home + ue.Vector(1400, -1400, 0))
            assert "1140/1140" in guest.get_selection_message(), guest.get_selection_message()
            if not canopy_test:
                ue.log("GARDEN PIE passed, guest NGT_U03 123/123 to 141/141 and NGT_B04 950/950 to 1140/1140")
                return True
        elif phase == 14:
            if guest.observed_balance() < 800:
                return False
            click("NGT_B07")
            assert guest.confirm_building(screen(home + ue.Vector(0, -2600, 0)))
        elif phase == 15:
            if len(buildings) < 6 or guest.observed_balance() < 490:
                return False
            click("NGT_B09")
            assert guest.confirm_building(screen(home + ue.Vector(1800, 1400, 0)))
        elif phase == 16:
            if len(buildings) < 7 or guest.observed_balance() < 1800:
                return False
            select(home + ue.Vector(1800, 1400, 0))
            assert "未研究永夜天幕" in guest.get_selection_message(), guest.get_selection_message()
            select(home + ue.Vector(-1900, 900, 0))
        elif phase == 17:
            click("Age3")
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 18:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 93 or guest.observed_balance() < 950:
                return False
            click("NGT_T09")
        elif phase == 19:
            if guest.observed_studies() != 3:
                return False
            select(home + ue.Vector(1800, 1400, 0))
            assert "击毁空军后加速 5 秒" in guest.get_selection_message(), guest.get_selection_message()
            ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
            ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestCanopyTarget", host)
        elif phase == 20:
            if "间隔 0.75 秒" not in guest.get_selection_message():
                return False
            ue.log("GARDEN canopy " + guest.get_selection_message())
            start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
        elif phase == 21:
            if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 5.3:
                return False
            assert "间隔 1 秒" in guest.get_selection_message(), guest.get_selection_message()
            assert host.observed_studies() == 0
            ue.log("GARDEN PIE passed, guest NGT_B09 interval 1 to 0.75 to 1 after interceptor kill")
            return True
    elif phase == 9:
        assert guest.observed_studies() == 0
        click("ARC_T01")
        click("Age2")
        start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
    elif phase == 10:
        if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 83 or guest.observed_balance() < 1500:
            return False
        assert guest.observed_studies() == 1 and host.observed_studies() == 0
        click("ARC_T02")
        click("ARC_B08")
        assert guest.confirm_building(screen(home + ue.Vector(1800, 1400, 0)))
    elif phase == 11:
        if len(buildings) < 6:
            return False
        select(home + ue.Vector(1800, 1400, 0))
    elif phase == 12:
        click("ARC_U10")
    elif phase == 13:
        plane = next((u for u in units if u.get_name() not in original and u.actor_has_tag("ARC_U10_Mesh")), None)
        if not plane:
            return False
        plane_name = plane.get_name()
        assert plane.get_actor_location().z > 1100
        select(plane.get_actor_location())
        assert "风暴狮鹫" in guest.get_selection_message(), guest.get_selection_message()
        guest.command_at(screen(home + ue.Vector(-800, -2500, 0)), False, False)
    elif phase == 14:
        plane = next(u for u in units if u.get_name() == plane_name)
        point = plane.get_actor_location()
        assert plane.actor_has_tag("ARC_U10_Mesh") and point.z > 1100
        if abs(point.x - home.x + 800) > 60 or abs(point.y - home.y + 2500) > 60:
            return False
        assert host.battle_seat() == 0 and guest.battle_seat() == 1
        ue.log("GARDEN guest built ARC_B08, trained and moved ARC_U10 at flight altitude")
        click("ARC_B07")
        assert guest.confirm_building(screen(home + ue.Vector(0, -2600, 0)))
    elif phase == 15:
        factory = next((b for b in buildings if b.actor_has_tag("ARC_B07_Mesh")), None)
        if not factory:
            return False
        select(factory.get_actor_location())
    elif phase == 16:
        click("ARC_U09")
    elif phase == 17:
        healer = next((u for u in units if u.actor_has_tag("ARC_U09_Mesh")), None)
        if not healer:
            return False
        select(healer.get_actor_location())
        assert "治愈术士" in guest.get_selection_message()
        guest.command_at(screen(home + ue.Vector(-900, -2100, 0)), False, False)
    elif phase == 18:
        healer = next(u for u in units if u.actor_has_tag("ARC_U09_Mesh"))
        plane = next(u for u in units if u.get_name() == plane_name)
        point = healer.get_actor_location()
        if abs(point.x - home.x + 900) > 60 or abs(point.y - home.y + 2100) > 60:
            return False
        ue.GameplayStatics.set_global_time_dilation(host.get_world(), 1.0)
        ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestPatient Wound", host)
    elif phase == 19:
        plane = next(u for u in units if u.get_name() == plane_name)
        select(plane.get_actor_location())
        assert "194/284" in guest.get_selection_message(), guest.get_selection_message()
        healer = next(u for u in units if u.actor_has_tag("ARC_U09_Mesh"))
        select(healer.get_actor_location())
        guest.command_at(screen(plane.get_actor_location()), False, False)
    elif phase == 20:
        if "持续治疗中" not in guest.get_selection_message():
            return False
        start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
    elif phase == 21:
        if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 5.1:
            return False
        assert "右键 9 米" in guest.get_selection_message(), guest.get_selection_message()
        plane = next(u for u in units if u.get_name() == plane_name)
        select(plane.get_actor_location())
        assert "284/284" in guest.get_selection_message(), guest.get_selection_message()
        ue.SystemLibrary.execute_console_command(host.get_world(), "Realm.TestPatient Observe", host)
        assert guest.observed_studies() == 2 and host.observed_studies() == 0
        ue.GameplayStatics.set_global_time_dilation(host.get_world(), 5.0)
        select(home + ue.Vector(-1900, 900, 0))
    elif phase == 22:
        if guest.observed_balance() < 1800:
            return False
        click("Age3")
        start_age = ue.GameplayStatics.get_time_seconds(host.get_world())
    elif phase == 23:
        if ue.GameplayStatics.get_time_seconds(host.get_world()) - start_age < 93 or guest.observed_balance() < 950:
            return False
        assert guest.observed_studies() == 2
        click("ARC_T03")
    elif phase == 24:
        if guest.observed_studies() < 3:
            return False
        assert guest.observed_studies() == 3 and host.observed_studies() == 0
        ue.log("GARDEN PIE passed, guest healed ARC_U10 and completed three studies across three ages")
        return True
    ue.log(f"GARDEN roster phase {phase} balance {guest.observed_balance()}")
    phase += 1
    last = frames
    return False


def tick(_dt):
    global done, frames
    try:
        if done:
            if not levels.is_in_play_in_editor():
                ue.unregister_slate_post_tick_callback(handle)
                ue.EditorPythonScripting.set_keep_python_script_alive(False)
            return
        if time.monotonic() - started > (330 if ultimate_test or dragon_test else 210):
            raise RuntimeError("PIE timeout in phase %s" % phase)
        if levels.is_in_play_in_editor():
            frames += 1
            if frames >= 90 and check():
                done = True
                levels.editor_request_end_play()
    except Exception:
        ue.log_error(traceback.format_exc())
        done = True
        if levels.is_in_play_in_editor():
            levels.editor_request_end_play()


started = time.monotonic()
frames = 0
done = False
ue.EditorPythonScripting.set_keep_python_script_alive(True)
handle = ue.register_slate_post_tick_callback(tick)
levels.editor_request_begin_play()
