/* racelevels.cpp: the makers of all levels that this overlay holds, entered in the list of levels when it is
   loaded: the arenas, the races, and the touch challenge on every track both ways round. */
#include "ds.h"
#include "nitro.h"

extern "C" {

/* a maker stands in the list; the only function of its table makes the level when its number is asked for */
typedef struct LevelMaker {
    const void *vt;                             /* 0 */
    struct LevelMaker *prev, *next;             /* 4 */
    const void *info;                           /* C: the number, the name of the file and what else belongs to it */
} LevelMaker;                                   /* 10 */

extern u8 vtRaceLevelMaker[], vtTouchLevelMaker[];

extern LevelMaker battleFireMountainMaker, battleDarkwaterBeachMaker, battleIciclePyramidMaker,
      battleSmokeysCastleMaker, forwardAncientLakeMaker, forwardFossilCanyonMaker, forwardJungleFallsMaker,
      forwardHotTopVolcanoMaker, forwardEverfrostPeakMaker, forwardWalrusCoveMaker, forwardSnowballValleyMaker,
      forwardFrostyVillageMaker, forwardWhaleBayMaker, forwardPirateLagoonMaker, forwardCrescentIslandMaker,
      forwardTreasureCavesMaker, forwardBoulderCanyonMaker, forwardGreenwoodVillageMaker, forwardWindmillPlainsMaker,
      forwardHauntedWoodsMaker, forwardSpaceDustAlleyMaker, forwardDarkmoonCavernsMaker, forwardSpaceportAlphaMaker,
      forwardStarCityMaker, forwardThunderCoveMaker, forwardMeanderingMountMaker, forwardSplashdownPassMaker,
      forwardStrangledShrineMaker, btcAncientLakeMaker, btcFossilCanyonMaker, btcJungleFallsMaker,
      btcHotTopVolcanoMaker, btcEverfrostPeakMaker, btcWalrusCoveMaker, btcSnowballValleyMaker, btcFrostyVillageMaker,
      btcWhaleBayMaker, btcPirateLagoonMaker, btcCrescentIslandMaker, btcTreasureCavesMaker, btcBoulderCanyonMaker,
      btcGreenwoodVillageMaker, btcWindmillPlainsMaker, btcHauntedWoodsMaker, btcSpaceDustAlleyMaker,
      btcDarkmoonCavernsMaker, btcSpaceportAlphaMaker, btcStarCityMaker, reverseBtcAncientLakeMaker,
      reverseBtcFossilCanyonMaker, reverseBtcJungleFallsMaker, reverseBtcHotTopVolcanoMaker,
      reverseBtcEverfrostPeakMaker, reverseBtcWalrusCoveMaker, reverseBtcSnowballValleyMaker,
      reverseBtcFrostyVillageMaker, reverseBtcWhaleBayMaker, reverseBtcPirateLagoonMaker, reverseBtcCrescentIslandMaker,
      reverseBtcTreasureCavesMaker, reverseBtcBoulderCanyonMaker, reverseBtcGreenwoodVillageMaker,
      reverseBtcWindmillPlainsMaker, reverseBtcHauntedWoodsMaker, reverseBtcSpaceDustAlleyMaker,
      reverseBtcDarkmoonCavernsMaker, reverseBtcSpaceportAlphaMaker, reverseBtcStarCityMaker;
/* the same makers in rows, as the program reaches them; the two outside the rows lie 0xC behind these places */
extern u8 raceMakersAlone[], raceMakers1[], raceMakers2[], raceMakers3[], raceMakers4[], touchMakersAlone[],
      touchMakers1[], touchMakers2[], touchMakers3[], touchMakers4[], touchMakers5[], touchMakers6[];
extern NitroDtorLink battleFireMountainLink, battleDarkwaterBeachLink, battleIciclePyramidLink, battleSmokeysCastleLink,
      forwardAncientLakeLink, forwardFossilCanyonLink, forwardJungleFallsLink, forwardHotTopVolcanoLink,
      forwardEverfrostPeakLink, forwardWalrusCoveLink, forwardSnowballValleyLink, forwardFrostyVillageLink,
      forwardWhaleBayLink, forwardPirateLagoonLink, forwardCrescentIslandLink, forwardTreasureCavesLink,
      forwardBoulderCanyonLink, forwardGreenwoodVillageLink, forwardWindmillPlainsLink, forwardHauntedWoodsLink,
      forwardSpaceDustAlleyLink, forwardDarkmoonCavernsLink, forwardSpaceportAlphaLink, forwardStarCityLink,
      forwardThunderCoveLink, forwardMeanderingMountLink, forwardSplashdownPassLink, forwardStrangledShrineLink,
      btcAncientLakeLink, btcFossilCanyonLink, btcJungleFallsLink, btcHotTopVolcanoLink, btcEverfrostPeakLink,
      btcWalrusCoveLink, btcSnowballValleyLink, btcFrostyVillageLink, btcWhaleBayLink, btcPirateLagoonLink,
      btcCrescentIslandLink, btcTreasureCavesLink, btcBoulderCanyonLink, btcGreenwoodVillageLink, btcWindmillPlainsLink,
      btcHauntedWoodsLink, btcSpaceDustAlleyLink, btcDarkmoonCavernsLink, btcSpaceportAlphaLink, btcStarCityLink,
      reverseBtcAncientLakeLink, reverseBtcFossilCanyonLink, reverseBtcJungleFallsLink, reverseBtcHotTopVolcanoLink,
      reverseBtcEverfrostPeakLink, reverseBtcWalrusCoveLink, reverseBtcSnowballValleyLink, reverseBtcFrostyVillageLink,
      reverseBtcWhaleBayLink, reverseBtcPirateLagoonLink, reverseBtcCrescentIslandLink, reverseBtcTreasureCavesLink,
      reverseBtcBoulderCanyonLink, reverseBtcGreenwoodVillageLink, reverseBtcWindmillPlainsLink,
      reverseBtcHauntedWoodsLink, reverseBtcSpaceDustAlleyLink, reverseBtcDarkmoonCavernsLink,
      reverseBtcSpaceportAlphaLink, reverseBtcStarCityLink;
extern const u8 battleFireMountainInfo[], battleDarkwaterBeachInfo[], battleIciclePyramidInfo[],
      battleSmokeysCastleInfo[], forwardAncientLakeInfo[], forwardFossilCanyonInfo[], forwardJungleFallsInfo[],
      forwardHotTopVolcanoInfo[], forwardEverfrostPeakInfo[], forwardWalrusCoveInfo[], forwardSnowballValleyInfo[],
      forwardFrostyVillageInfo[], forwardWhaleBayInfo[], forwardPirateLagoonInfo[], forwardCrescentIslandInfo[],
      forwardTreasureCavesInfo[], forwardBoulderCanyonInfo[], forwardGreenwoodVillageInfo[],
      forwardWindmillPlainsInfo[], forwardHauntedWoodsInfo[], forwardSpaceDustAlleyInfo[], forwardDarkmoonCavernsInfo[],
      forwardSpaceportAlphaInfo[], forwardStarCityInfo[], forwardThunderCoveInfo[], forwardMeanderingMountInfo[],
      forwardSplashdownPassInfo[], forwardStrangledShrineInfo[], btcAncientLakeInfo[], btcFossilCanyonInfo[],
      btcJungleFallsInfo[], btcHotTopVolcanoInfo[], btcEverfrostPeakInfo[], btcWalrusCoveInfo[],
      btcSnowballValleyInfo[], btcFrostyVillageInfo[], btcWhaleBayInfo[], btcPirateLagoonInfo[],
      btcCrescentIslandInfo[], btcTreasureCavesInfo[], btcBoulderCanyonInfo[], btcGreenwoodVillageInfo[],
      btcWindmillPlainsInfo[], btcHauntedWoodsInfo[], btcSpaceDustAlleyInfo[], btcDarkmoonCavernsInfo[],
      btcSpaceportAlphaInfo[], btcStarCityInfo[], reverseBtcAncientLakeInfo[], reverseBtcFossilCanyonInfo[],
      reverseBtcJungleFallsInfo[], reverseBtcHotTopVolcanoInfo[], reverseBtcEverfrostPeakInfo[],
      reverseBtcWalrusCoveInfo[], reverseBtcSnowballValleyInfo[], reverseBtcFrostyVillageInfo[],
      reverseBtcWhaleBayInfo[], reverseBtcPirateLagoonInfo[], reverseBtcCrescentIslandInfo[],
      reverseBtcTreasureCavesInfo[], reverseBtcBoulderCanyonInfo[], reverseBtcGreenwoodVillageInfo[],
      reverseBtcWindmillPlainsInfo[], reverseBtcHauntedWoodsInfo[], reverseBtcSpaceDustAlleyInfo[],
      reverseBtcDarkmoonCavernsInfo[], reverseBtcSpaceportAlphaInfo[], reverseBtcStarCityInfo[];

LevelMaker *sceneMakerInit(LevelMaker *self, const void *info);
void *arenaModeInit(void *self);
void *touchMakerDestroy(void *self);

#define MAKER_ADD(maker, row, offset, table, info, end, link) \
    sceneMakerInit(maker, info); \
    ((LevelMaker *) (row + offset))->vt = table; \
    __register_global_object(maker, end, &link)
#define RACE_ADD(maker, row, offset, info, link) \
    MAKER_ADD(maker, row, offset, vtRaceLevelMaker, info, arenaModeInit, link)
#define TOUCH_ADD(maker, row, offset, info, link) \
    MAKER_ADD(maker, row, offset, vtTouchLevelMaker, info, touchMakerDestroy, link)

/* @implements ov0:020F7298 ds raceLevelsRegister
   four arenas and the twenty-four tracks */
void raceLevelsRegister(void) {
    /* 80 battle_fire_mountain.lev */
    RACE_ADD(&battleFireMountainMaker, raceMakers2, 0x10, battleFireMountainInfo, battleFireMountainLink);
    /* 81 battle_darkwater_beach.lev */
    RACE_ADD(&battleDarkwaterBeachMaker, raceMakers4, 0x50, battleDarkwaterBeachInfo, battleDarkwaterBeachLink);
    /* 82 battle_icicle_pyramid.lev */
    RACE_ADD(&battleIciclePyramidMaker, raceMakers4, 0x0, battleIciclePyramidInfo, battleIciclePyramidLink);
    /* 83 battle_smokeys_castle.lev */
    RACE_ADD(&battleSmokeysCastleMaker, raceMakers2, 0x30, battleSmokeysCastleInfo, battleSmokeysCastleLink);
    /* 51 forward_ancient_lake.lev */
    RACE_ADD(&forwardAncientLakeMaker, raceMakers3, 0x40, forwardAncientLakeInfo, forwardAncientLakeLink);
    /* 52 forward_fossil_canyon.lev */
    RACE_ADD(&forwardFossilCanyonMaker, raceMakersAlone, 0xC, forwardFossilCanyonInfo, forwardFossilCanyonLink);
    /* 53 forward_jungle_falls.lev */
    RACE_ADD(&forwardJungleFallsMaker, raceMakers3, 0x10, forwardJungleFallsInfo, forwardJungleFallsLink);
    /* 54 forward_hot_top_volcano.lev */
    RACE_ADD(&forwardHotTopVolcanoMaker, raceMakers2, 0x40, forwardHotTopVolcanoInfo, forwardHotTopVolcanoLink);
    /* 55 forward_everfrost_peak.lev */
    RACE_ADD(&forwardEverfrostPeakMaker, raceMakers3, 0x50, forwardEverfrostPeakInfo, forwardEverfrostPeakLink);
    /* 56 forward_walrus_cove.lev */
    RACE_ADD(&forwardWalrusCoveMaker, raceMakers3, 0x70, forwardWalrusCoveInfo, forwardWalrusCoveLink);
    /* 57 forward_snowball_valley.lev */
    RACE_ADD(&forwardSnowballValleyMaker, raceMakers4, 0x30, forwardSnowballValleyInfo, forwardSnowballValleyLink);
    /* 58 forward_frosty_village.lev */
    RACE_ADD(&forwardFrostyVillageMaker, raceMakers4, 0x60, forwardFrostyVillageInfo, forwardFrostyVillageLink);
    /* 59 forward_whale_bay.lev */
    RACE_ADD(&forwardWhaleBayMaker, raceMakers1, 0x50, forwardWhaleBayInfo, forwardWhaleBayLink);
    /* 5A forward_pirate_lagoon.lev */
    RACE_ADD(&forwardPirateLagoonMaker, raceMakers1, 0x70, forwardPirateLagoonInfo, forwardPirateLagoonLink);
    /* 5B forward_crescent_island.lev */
    RACE_ADD(&forwardCrescentIslandMaker, raceMakers4, 0x10, forwardCrescentIslandInfo, forwardCrescentIslandLink);
    /* 5C forward_treasure_caves.lev */
    RACE_ADD(&forwardTreasureCavesMaker, raceMakers2, 0x70, forwardTreasureCavesInfo, forwardTreasureCavesLink);
    /* 5D forward_boulder_canyon.lev */
    RACE_ADD(&forwardBoulderCanyonMaker, raceMakers2, 0x60, forwardBoulderCanyonInfo, forwardBoulderCanyonLink);
    /* 5E forward_greenwood_village.lev */
    RACE_ADD(&forwardGreenwoodVillageMaker, raceMakers4, 0x20,
              forwardGreenwoodVillageInfo, forwardGreenwoodVillageLink);
    /* 5F forward_windmill_plains.lev */
    RACE_ADD(&forwardWindmillPlainsMaker, raceMakers3, 0x60, forwardWindmillPlainsInfo, forwardWindmillPlainsLink);
    /* 60 forward_haunted_woods.lev */
    RACE_ADD(&forwardHauntedWoodsMaker, raceMakers4, 0x40, forwardHauntedWoodsInfo, forwardHauntedWoodsLink);
    /* 61 forward_space_dust_alley.lev */
    RACE_ADD(&forwardSpaceDustAlleyMaker, raceMakers1, 0x60, forwardSpaceDustAlleyInfo, forwardSpaceDustAlleyLink);
    /* 62 forward_darkmoon_caverns.lev */
    RACE_ADD(&forwardDarkmoonCavernsMaker, raceMakers3, 0x20, forwardDarkmoonCavernsInfo, forwardDarkmoonCavernsLink);
    /* 63 forward_spaceport_alpha.lev */
    RACE_ADD(&forwardSpaceportAlphaMaker, raceMakers2, 0x0, forwardSpaceportAlphaInfo, forwardSpaceportAlphaLink);
    /* 64 forward_star_city.lev */
    RACE_ADD(&forwardStarCityMaker, raceMakers2, 0x50, forwardStarCityInfo, forwardStarCityLink);
    /* C4 forward_thunder_cove.lev */
    RACE_ADD(&forwardThunderCoveMaker, raceMakers3, 0x0, forwardThunderCoveInfo, forwardThunderCoveLink);
    /* C5 forward_meandering_mount.lev */
    RACE_ADD(&forwardMeanderingMountMaker, raceMakers3, 0x30, forwardMeanderingMountInfo, forwardMeanderingMountLink);
    /* C6 forward_splashdown_pass.lev */
    RACE_ADD(&forwardSplashdownPassMaker, raceMakers2, 0x20, forwardSplashdownPassInfo, forwardSplashdownPassLink);
    /* C7 forward_strangled_shrine.lev */
    RACE_ADD(&forwardStrangledShrineMaker, raceMakers4, 0x70, forwardStrangledShrineInfo, forwardStrangledShrineLink);
}

/* @implements ov0:020F76A8 ds touchLevelsRegister
   the touch challenge on twenty tracks, and on the same turned round */
void touchLevelsRegister(void) {
    /* 29 btc_ancient_lake.lev */
    TOUCH_ADD(&btcAncientLakeMaker, touchMakers5, 0x10, btcAncientLakeInfo, btcAncientLakeLink);
    /* 2A btc_fossil_canyon.lev */
    TOUCH_ADD(&btcFossilCanyonMaker, touchMakersAlone, 0x1C, btcFossilCanyonInfo, btcFossilCanyonLink);
    /* 2B btc_jungle_falls.lev */
    TOUCH_ADD(&btcJungleFallsMaker, touchMakers5, 0x40, btcJungleFallsInfo, btcJungleFallsLink);
    /* 2C btc_hot_top_volcano.lev */
    TOUCH_ADD(&btcHotTopVolcanoMaker, touchMakers5, 0x20, btcHotTopVolcanoInfo, btcHotTopVolcanoLink);
    /* 2D btc_everfrost_peak.lev */
    TOUCH_ADD(&btcEverfrostPeakMaker, touchMakers5, 0x50, btcEverfrostPeakInfo, btcEverfrostPeakLink);
    /* 2E btc_walrus_cove.lev */
    TOUCH_ADD(&btcWalrusCoveMaker, touchMakers5, 0x70, btcWalrusCoveInfo, btcWalrusCoveLink);
    /* 2F btc_snowball_valley.lev */
    TOUCH_ADD(&btcSnowballValleyMaker, touchMakers6, 0x10, btcSnowballValleyInfo, btcSnowballValleyLink);
    /* 30 btc_frosty_village.lev */
    TOUCH_ADD(&btcFrostyVillageMaker, touchMakers6, 0x30, btcFrostyVillageInfo, btcFrostyVillageLink);
    /* 31 btc_whale_bay.lev */
    TOUCH_ADD(&btcWhaleBayMaker, touchMakers1, 0x60, btcWhaleBayInfo, btcWhaleBayLink);
    /* 32 btc_pirate_lagoon.lev */
    TOUCH_ADD(&btcPirateLagoonMaker, touchMakers2, 0x20, btcPirateLagoonInfo, btcPirateLagoonLink);
    /* 33 btc_crescent_island.lev */
    TOUCH_ADD(&btcCrescentIslandMaker, touchMakers3, 0x60, btcCrescentIslandInfo, btcCrescentIslandLink);
    /* 34 btc_treasure_caves.lev */
    TOUCH_ADD(&btcTreasureCavesMaker, touchMakers2, 0x10, btcTreasureCavesInfo, btcTreasureCavesLink);
    /* 35 btc_boulder_canyon.lev */
    TOUCH_ADD(&btcBoulderCanyonMaker, touchMakers3, 0x20, btcBoulderCanyonInfo, btcBoulderCanyonLink);
    /* 36 btc_greenwood_village.lev */
    TOUCH_ADD(&btcGreenwoodVillageMaker, touchMakers2, 0x50, btcGreenwoodVillageInfo, btcGreenwoodVillageLink);
    /* 37 btc_windmill_plains.lev */
    TOUCH_ADD(&btcWindmillPlainsMaker, touchMakers3, 0x0, btcWindmillPlainsInfo, btcWindmillPlainsLink);
    /* 38 btc_haunted_woods.lev */
    TOUCH_ADD(&btcHauntedWoodsMaker, touchMakers3, 0x40, btcHauntedWoodsInfo, btcHauntedWoodsLink);
    /* 39 btc_space_dust_alley.lev */
    TOUCH_ADD(&btcSpaceDustAlleyMaker, touchMakers4, 0x0, btcSpaceDustAlleyInfo, btcSpaceDustAlleyLink);
    /* 3A btc_darkmoon_caverns.lev */
    TOUCH_ADD(&btcDarkmoonCavernsMaker, touchMakers4, 0x20, btcDarkmoonCavernsInfo, btcDarkmoonCavernsLink);
    /* 3B btc_spaceport_alpha.lev */
    TOUCH_ADD(&btcSpaceportAlphaMaker, touchMakers4, 0x50, btcSpaceportAlphaInfo, btcSpaceportAlphaLink);
    /* 3C btc_star_city.lev */
    TOUCH_ADD(&btcStarCityMaker, touchMakers5, 0x0, btcStarCityInfo, btcStarCityLink);
    /* 65 reverse_btc_ancient_lake.lev */
    TOUCH_ADD(&reverseBtcAncientLakeMaker, touchMakers4, 0x70, reverseBtcAncientLakeInfo, reverseBtcAncientLakeLink);
    /* 66 reverse_btc_fossil_canyon.lev */
    TOUCH_ADD(&reverseBtcFossilCanyonMaker, touchMakersAlone, 0xC,
              reverseBtcFossilCanyonInfo, reverseBtcFossilCanyonLink);
    /* 67 reverse_btc_jungle_falls.lev */
    TOUCH_ADD(&reverseBtcJungleFallsMaker, touchMakers5, 0x60, reverseBtcJungleFallsInfo, reverseBtcJungleFallsLink);
    /* 68 reverse_btc_hot_top_volcano.lev */
    TOUCH_ADD(&reverseBtcHotTopVolcanoMaker, touchMakers6, 0x20,
              reverseBtcHotTopVolcanoInfo, reverseBtcHotTopVolcanoLink);
    /* 69 reverse_btc_everfrost_peak.lev */
    TOUCH_ADD(&reverseBtcEverfrostPeakMaker, touchMakers2, 0x40,
              reverseBtcEverfrostPeakInfo, reverseBtcEverfrostPeakLink);
    /* 6A reverse_btc_walrus_cove.lev */
    TOUCH_ADD(&reverseBtcWalrusCoveMaker, touchMakers2, 0x0, reverseBtcWalrusCoveInfo, reverseBtcWalrusCoveLink);
    /* 6B reverse_btc_snowball_valley.lev */
    TOUCH_ADD(&reverseBtcSnowballValleyMaker, touchMakers3, 0x10,
              reverseBtcSnowballValleyInfo, reverseBtcSnowballValleyLink);
    /* 6C reverse_btc_frosty_village.lev */
    TOUCH_ADD(&reverseBtcFrostyVillageMaker, touchMakers3, 0x30,
              reverseBtcFrostyVillageInfo, reverseBtcFrostyVillageLink);
    /* 6D reverse_btc_whale_bay.lev */
    TOUCH_ADD(&reverseBtcWhaleBayMaker, touchMakers4, 0x10, reverseBtcWhaleBayInfo, reverseBtcWhaleBayLink);
    /* 6E reverse_btc_pirate_lagoon.lev */
    TOUCH_ADD(&reverseBtcPirateLagoonMaker, touchMakers4, 0x60, reverseBtcPirateLagoonInfo, reverseBtcPirateLagoonLink);
    /* 6F reverse_btc_crescent_island.lev */
    TOUCH_ADD(&reverseBtcCrescentIslandMaker, touchMakers6, 0x0,
              reverseBtcCrescentIslandInfo, reverseBtcCrescentIslandLink);
    /* 70 reverse_btc_treasure_caves.lev */
    TOUCH_ADD(&reverseBtcTreasureCavesMaker, touchMakers4, 0x30,
              reverseBtcTreasureCavesInfo, reverseBtcTreasureCavesLink);
    /* 71 reverse_btc_boulder_canyon.lev */
    TOUCH_ADD(&reverseBtcBoulderCanyonMaker, touchMakers2, 0x30,
              reverseBtcBoulderCanyonInfo, reverseBtcBoulderCanyonLink);
    /* 72 reverse_btc_greenwood_village.lev */
    TOUCH_ADD(&reverseBtcGreenwoodVillageMaker, touchMakers2, 0x60,
              reverseBtcGreenwoodVillageInfo, reverseBtcGreenwoodVillageLink);
    /* 73 reverse_btc_windmill_plains.lev */
    TOUCH_ADD(&reverseBtcWindmillPlainsMaker, touchMakers4, 0x40,
              reverseBtcWindmillPlainsInfo, reverseBtcWindmillPlainsLink);
    /* 74 reverse_btc_haunted_woods.lev */
    TOUCH_ADD(&reverseBtcHauntedWoodsMaker, touchMakers5, 0x30, reverseBtcHauntedWoodsInfo, reverseBtcHauntedWoodsLink);
    /* 75 reverse_btc_space_dust_alley.lev */
    TOUCH_ADD(&reverseBtcSpaceDustAlleyMaker, touchMakers1, 0x70,
              reverseBtcSpaceDustAlleyInfo, reverseBtcSpaceDustAlleyLink);
    /* 76 reverse_btc_darkmoon_caverns.lev */
    TOUCH_ADD(&reverseBtcDarkmoonCavernsMaker, touchMakers3, 0x50,
              reverseBtcDarkmoonCavernsInfo, reverseBtcDarkmoonCavernsLink);
    /* 77 reverse_btc_spaceport_alpha.lev */
    TOUCH_ADD(&reverseBtcSpaceportAlphaMaker, touchMakers2, 0x70,
              reverseBtcSpaceportAlphaInfo, reverseBtcSpaceportAlphaLink);
    /* 78 reverse_btc_star_city.lev */
    TOUCH_ADD(&reverseBtcStarCityMaker, touchMakers3, 0x70, reverseBtcStarCityInfo, reverseBtcStarCityLink);
}

}
