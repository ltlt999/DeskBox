#pragma once
#include "core.h"

struct RuleCatData {
    const wchar_t* id;
    const wchar_t* label_zh;
    const wchar_t* label_en;
    const wchar_t* emoji;
    const wchar_t* const* exe; int exe_n;
    const wchar_t* const* name; int name_n;
    const wchar_t* const* token; int token_n;
    const wchar_t* const* prod; int prod_n;
    const wchar_t* const* path; int path_n;
    const wchar_t* const* dir; int dir_n;
    const wchar_t* const* exclude; int exclude_n;
};

static const wchar_t* const kSoft0_EXE[] = {
    L"chrome.exe", L"msedge.exe", L"firefox.exe", L"brave.exe", L"opera.exe", L"opera_gx.exe",
    L"360chrome.exe", L"360se.exe", L"360chrome_x.exe", L"sogouexplorer.exe", L"liebao.exe",
    L"qqbrowser.exe", L"iexplore.exe", L"vivaldi.exe", L"centbrowser.exe", L"tor.exe",
    L"thorium.exe", L"yandex.exe", L"whale.exe", L"maxthon.exe", L"chromium.exe",
    L"supermium.exe", L"firedragon.exe", L"waterfox.exe", L"palemoon.exe", L"basilisk.exe",
};
static const wchar_t* const kSoft0_NAME[] = {
    L"google chrome", L"chrome", L"microsoft edge", L"edge浏览器", L"firefox", L"火狐", L"opera",
    L"opera gx", L"brave", L"浏览器", L"极速浏览器", L"安全浏览器", L"360浏览器", L"360极速", L"搜狗浏览器", L"猎豹浏览器",
    L"猎豹安全", L"qq浏览器", L"遨游浏览器", L"傲游浏览器", L"vivaldi", L"百分浏览器", L"cent browser", L"chromium",
    L"thorium", L"yandex", L"洋葱浏览器", L"tor browser", L"星愿浏览器", L"绿浏览器", L"闪游", L"世界之窗",
    L"theworld", L"internet explorer",
};
static const wchar_t* const kSoft0_TOKEN[] = { L"" };
static const wchar_t* const kSoft0_PROD[] = {
    L"google chrome", L"google llc", L"microsoft edge", L"microsoft corporation",
    L"mozilla firefox", L"mozilla", L"chromium", L"brave software", L"opera software",
    L"360安全浏览器", L"360.cn", L"360浏览器", L"sogou", L"搜狗", L"liebao", L"cheetah", L"猎豹",
    L"yandex browser", L"vivaldi technologies",
};
static const wchar_t* const kSoft0_PATH[] = {
    L"\\google\\chrome", L"\\microsoft\\edge", L"\\mozilla firefox", L"\\opera", L"\\brave",
    L"\\vivaldi", L"360chrome", L"360se6", L"sogouexplorer", L"qqbrowser", L"\\centbrowser",
    L"\\thorium", L"\\chromium", L"\\yandex", L"\\maxthon", L"\\waterfox",
};
static const wchar_t* const kSoft0_DIR[] = { L"" };
static const wchar_t* const kSoft0_EXCLUDE[] = {
    L"游戏", L"下载", L"网盘",
};

static const wchar_t* const kSoft1_EXE[] = {
    L"wechat.exe", L"weixin.exe", L"wechatweb.exe", L"qq.exe", L"tim.exe", L"dingtalk.exe",
    L"feishu.exe", L"lark.exe", L"wxwork.exe", L"telegram.exe", L"discord.exe", L"slack.exe",
    L"whatsapp.exe", L"skype.exe", L"viber.exe", L"line.exe", L"signal.exe", L"element.exe",
    L"messenger.exe", L"aliworkbench.exe", L"aliim.exe", L"wangwang.exe", L"momo.exe",
    L"soul.exe",
};
static const wchar_t* const kSoft1_NAME[] = {
    L"微信", L"wechat", L"weixin", L"wechatwin", L"qq", L"腾讯qq", L"tim", L"钉钉", L"dingtalk",
    L"企业微信", L"微信企业版", L"wxwork", L"飞书", L"feishu", L"lark", L"telegram", L"电报", L"discord",
    L"whatsapp", L"skype", L"阿里旺旺", L"旺旺", L"贸易通", L"米聊", L"陌陌", L"探探", L"soul", L"viber",
    L"line", L"signal", L"messenger", L"聊天", L"即时通讯", L"通讯", L"好友", L"社群", L"交友", L"朋友圈",
    L"扫码登录",
};
static const wchar_t* const kSoft1_TOKEN[] = {
    L"qq", L"im", L"wx",
};
static const wchar_t* const kSoft1_PROD[] = {
    L"tencent wechat", L"wechat", L"微信", L"tencent", L"腾讯", L"dingtalk", L"钉钉",
    L"lark technologies", L"feishu", L"telegram desktop", L"telegram fz", L"discord inc",
    L"slack", L"whatsapp", L"skype", L"microsoft skype", L"阿里旺旺", L"wangwang",
};
static const wchar_t* const kSoft1_PATH[] = {
    L"\\tencent\\wechat", L"\\wechat", L"\\weixin", L"\\tencent\\qq", L"\\tim", L"\\dingtalk",
    L"\\feishu", L"\\lark", L"\\wxwork", L"\\telegram", L"\\discord", L"\\slack",
    L"\\whatsapp",
};
static const wchar_t* const kSoft1_DIR[] = { L"" };
static const wchar_t* const kSoft1_EXCLUDE[] = {
    L"音乐", L"视频", L"浏览器", L"游戏", L"文档", L"会议", L"支付", L"邮箱",
};

static const wchar_t* const kSoft2_EXE[] = {
    L"potplayer.exe", L"potplayermini.exe", L"potplayer64.exe", L"kmplayer.exe",
    L"kmplayer64.exe", L"vlc.exe", L"vlc3.exe", L"wmplayer.exe", L"mpv.exe", L"mpc-hc.exe",
    L"mpc-hc64.exe", L"mpc-be.exe", L"mpc-be64.exe", L"youku.exe", L"iqiyi.exe",
    L"qiyimedia.exe", L"tencentvideo.exe", L"qlive.exe", L"bilibili.exe", L"qqmusic.exe",
    L"qqmusicplayer.exe", L"cloudmusic.exe", L"foobar2000.exe", L"kugou.exe",
    L"kugoumusic.exe", L"kuwo.exe", L"kuwomusic.exe", L"spotify.exe", L"dandanplay.exe",
    L"obs64.exe", L"obs32.exe", L"obs.exe", L"audacity.exe", L"fl64.exe", L"fl32.exe",
    L"flstudio.exe", L"cubase.exe", L"ableton live.exe", L"adobe audition.exe",
    L"audition.exe", L"formatfactory.exe", L"handbrake.exe", L"mkvmerge.exe",
    L"mkvtoolnix.exe", L"kodi.exe", L"plex.exe",
};
static const wchar_t* const kSoft2_NAME[] = {
    L"potplayer", L"potplayer64", L"完美解码", L"万能播放器", L"kmplayer", L"vlc media player", L"vlc",
    L"windows media player", L"mpv", L"mpc-hc", L"mpc-be", L"爱奇艺", L"iqiyi", L"奇异果", L"优酷",
    L"youku", L"腾讯视频", L"qlive", L"bilibili", L"哔哩哔哩", L"b站", L"弹幕", L"网易云音乐", L"cloudmusic",
    L"netease cloud music", L"qq音乐", L"qqmusic", L"酷狗音乐", L"酷狗", L"kugou", L"酷我音乐", L"酷我",
    L"kuwo", L"foobar2000", L"spotify", L"千千静听", L"虾米音乐", L"全民k歌", L"全民k歌", L"唱吧", L"抖音",
    L"快手", L"斗鱼", L"虎牙", L"企鹅电竞", L"直播", L"obs studio", L"obs", L"录屏", L"屏幕录制", L"音频", L"音乐",
    L"影视", L"视频", L"电影", L"电视剧", L"动漫", L"追剧", L"电台", L"收音机", L"铃声", L"格式工厂",
    L"format factory", L"handbrake", L"audacity", L"fl studio", L"cubase", L"ableton", L"混音",
    L"母带", L"播放器", L"影音", L"kodi", L"plex", L"投屏", L"听歌",
};
static const wchar_t* const kSoft2_TOKEN[] = {
    L"vlc", L"obs", L"mv", L"ktv", L"mv2",
};
static const wchar_t* const kSoft2_PROD[] = {
    L"potplayer", L"daum", L"daum communications", L"kmplayer", L"videolan",
    L"vlc media player", L"爱奇艺", L"iqiyi", L"youku", L"优酷", L"tencent video", L"腾讯视频",
    L"bilibili", L"网易云音乐", L"cloudmusic", L"netease", L"spotify", L"obs studio",
    L"obs project", L"audacity", L"image-line", L"fl studio", L"steinberg", L"ableton",
};
static const wchar_t* const kSoft2_PATH[] = {
    L"\\potplayer", L"\\kmplayer", L"\\videolan", L"\\vlc", L"\\iqiyi", L"\\youku",
    L"\\bilibili", L"\\cloudmusic", L"\\netease\\cloudmusic", L"\\kugou", L"\\kuwo",
    L"\\spotify", L"\\obs-studio", L"\\obs studio", L"\\audacity", L"\\tencent\\qqmusic",
    L"\\tencentvideo",
};
static const wchar_t* const kSoft2_DIR[] = { L"" };
static const wchar_t* const kSoft2_EXCLUDE[] = {
    L"游戏", L"剪辑", L"会议", L"网盘", L"下载",
};

static const wchar_t* const kSoft3_EXE[] = {
    L"steam.exe", L"steamwebhelper.exe", L"wegame.exe", L"tgp.exe", L"epicgameslauncher.exe",
    L"galaxyclient.exe", L"goggalaxy.exe", L"origin.exe", L"eadesktop.exe", L"eaapp.exe",
    L"battle.net.exe", L"riotclientservices.exe", L"riotclientux.exe",
    L"rockstargameslauncher.exe", L"itch.exe", L"paradox launcher.exe", L"amazon games.exe",
    L"xboxapp.exe", L"gamingservices.exe", L"ubisoftconnect.exe", L"upc.exe",
    L"leagueclient.exe", L"leagueclientux.exe", L"league of legends.exe", L"valorant.exe",
    L"valorant-win64-shipping.exe", L"overwatch.exe", L"hearthstone.exe",
    L"heroesofthestorm.exe", L"wow.exe", L"wowclassic.exe", L"diablo iv.exe", L"diablo4.exe",
    L"starcraft ii.exe", L"sc2.exe", L"dota2.exe", L"csgo.exe", L"cs2.exe", L"playgtav.exe",
    L"gta5.exe", L"gtav.exe", L"rdr2.exe", L"cyberpunk2077.exe", L"eldenring.exe",
    L"sekiro.exe", L"darksoulsiii.exe", L"darksouls.exe", L"ds3.exe", L"witcher3.exe",
    L"monsterhunterworld.exe", L"monsterhunterrise.exe", L"mhrise.exe", L"re2.exe", L"re4.exe",
    L"devilmaycry5.exe", L"tombraider.exe", L"acorigins.exe", L"acvalhalla.exe",
    L"assassinscreed.exe", L"farcry5.exe", L"farcry6.exe", L"watchdogs.exe", L"watchdogs2.exe",
    L"thedivision2.exe", L"forzahorizon5.exe", L"forza.exe", L"flightsimulator.exe",
    L"citiesskylines.exe", L"thesims4.exe", L"civilizationvi.exe", L"totalwar.exe",
    L"baldursgate3.exe", L"bg3.exe", L"pathofexile.exe", L"nomanssky.exe", L"subnautica.exe",
    L"dontstarve.exe", L"stardewvalley.exe", L"terraria.exe", L"hollowknight.exe",
    L"celeste.exe", L"cuphead.exe", L"deadcells.exe", L"hades.exe", L"slaythespire.exe",
    L"finalfantasyxiv.exe", L"ffxiv.exe", L"ffxiv_dx11.exe", L"tekken7.exe",
    L"streetfighterv.exe", L"mortal kombat 11.exe", L"fifa23.exe", L"fifa24.exe", L"fc24.exe",
    L"fc25.exe", L"nba2k24.exe", L"nba2k23.exe", L"efootball.exe", L"needforspeed.exe",
    L"assettocorsa.exe", L"eurotrucks2.exe", L"minecraft.exe", L"minecraftlauncher.exe",
    L"tlauncher.exe", L"hmcl.exe", L"pcl2.exe", L"roblox.exe", L"fortnite.exe",
    L"fortniteclient-win64-shipping.exe", L"tslgame.exe", L"pubg.exe", L"apexlegends.exe",
    L"r5apex.exe", L"rainbowsix.exe", L"rainbowsixsiege.exe", L"battlefield2042.exe",
    L"battlefieldv.exe", L"modernwarfare.exe", L"warzone.exe", L"naraka.exe", L"yuanShen.exe",
    L"genshinimpact.exe", L"starrail.exe", L"star-rail.exe", L"honkaiimpact3.exe", L"bh3.exe",
    L"zenlesszonezero.exe", L"wutheringwaves.exe", L"wuwa.exe", L"arknights.exe",
    L"azurlane.exe", L"girlsfrontline.exe", L"onmyoji.exe", L"identityv.exe",
    L"blackmythwukong.exe", L"palworld.exe", L"deltaforce.exe", L"escapefromtarkov.exe",
    L"tarkov.exe", L"warframe.exe", L"warframe.x64.exe", L"helldivers2.exe", L"oncehuman.exe",
    L"lethalcompany.exe", L"valheim.exe", L"hogwartslegacy.exe", L"starfield.exe",
    L"atomicheart.exe", L"wolong.exe", L"liesofp.exe", L"remnant2.exe", L"diablo iv.exe",
    L"overwatch.exe", L"marvelrivals.exe", L"pathofexile2.exe", L"grounded.exe",
    L"enshrouded.exe", L"rustclient.exe", L"factorio.exe", L"terraria.exe", L"subnautica.exe",
    L"satisfactory.exe", L"cyberpunk2077.exe", L"witcher3.exe", L"eldenring.exe",
    L"sekiro.exe", L"darksoulsiii.exe", L"gta5.exe", L"gtav.exe", L"rdr2.exe",
    L"reddeadredemption2.exe", L"stardewvalley.exe", L"hollowknight.exe", L"celeste.exe",
    L"hades.exe", L"deadcells.exe", L"rainbowsix.exe", L"r6.exe", L"modernwarfare.exe",
    L"warzone.exe", L"fortnite.exe", L"apexlegends.exe", L"r5apex.exe", L"tslgame.exe",
    L"pubg.exe", L"battlegrounds.exe", L"valorant.exe", L"leagueclient.exe", L"dnplayer.exe",
    L"ldplayer.exe", L"ldplayer9.exe", L"nox.exe", L"memu.exe", L"mumuplayer.exe",
    L"mumu9.exe", L"bluestacks.exe", L"hd-player.exe", L"gameloop.exe", L"aow_exe.exe",
    L"ppsspp.exe", L"ppssppwindows.exe", L"ppssppwindows64.exe", L"dolphin.exe", L"citra.exe",
    L"yuzu.exe", L"ryujinx.exe", L"rpcs3.exe", L"pcsx2.exe", L"cemu.exe", L"desmume.exe",
    L"melonds.exe", L"vbam.exe", L"mgba.exe", L"snes9x.exe", L"retroarch.exe", L"mame.exe",
    L"fceux.exe", L"xenia.exe", L"flycast.exe", L"nestopia.exe", L"project64.exe",
    L"duckstation.exe",
};
static const wchar_t* const kSoft3_NAME[] = {
    L"steam", L"蒸汽平台", L"epic games", L"epic游戏", L"epic商城", L"战网", L"battle.net", L"暴雪",
    L"blizzard", L"wegame", L"tgp", L"腾讯游戏平台", L"gog galaxy", L"gog.com", L"ubisoft connect",
    L"uplay", L"育碧", L"ea app", L"ea desktop", L"origin", L"橘子平台", L"riot client",
    L"riot games", L"拳头游戏", L"rockstar games", L"rockstar", L"r星", L"bethesda.net",
    L"bethesda", L"b社", L"itch.io", L"paradox interactive", L"paradox", L"2k launcher",
    L"amazon games", L"xbox app", L"xbox game bar", L"xbox", L"microsoft store游戏", L"start云游戏",
    L"腾讯start", L"网易云游戏", L"格来云", L"达龙云游戏", L"顺网云", L"海马云", L"菜鸡游戏", L"云电脑", L"云游戏", L"咪咕快游",
    L"天翼云游戏", L"英雄联盟", L"league of legends", L"英雄联盟手游", L"云顶之弈", L"teamfight tactics", L"无畏契约",
    L"valorant", L"瓦罗兰特", L"穿越火线", L"crossfire", L"穿越火线hd", L"地下城与勇士", L"dungeon fighter",
    L"qq飞车", L"飞车", L"qq炫舞", L"炫舞", L"qq三国", L"王者荣耀", L"王者", L"和平精英", L"game for peace",
    L"pubg mobile", L"刺激战场", L"绝地求生", L"pubg", L"火影忍者", L"火影", L"天涯明月刀", L"天刀", L"剑网3",
    L"剑侠情缘", L"剑三", L"天龙八部", L"欢乐斗地主", L"斗地主", L"欢乐麻将", L"腾讯棋牌", L"金铲铲", L"元梦之星", L"蛋仔派对",
    L"暗区突围", L"归龙潮", L"一人之下", L"梦幻西游", L"大话西游", L"倩女幽魂", L"逆水寒", L"永劫无间", L"naraka", L"永劫无间",
    L"naraka: bladepoint", L"阴阳师", L"onmyoji", L"明日之后", L"第五人格", L"identity v", L"光遇", L"光·遇",
    L"sky", L"明日方舟", L"arknights", L"少女前线", L"碧蓝航线", L"azur lane", L"战舰世界", L"坦克世界", L"战争雷霆",
    L"诛仙", L"完美世界", L"问道", L"神武", L"九阴真经", L"笑傲江湖", L"武林外传", L"征途", L"传奇", L"热血传奇", L"梦幻新诛仙",
    L"一梦江湖", L"楚留香", L"原神", L"genshin impact", L"genshin", L"崩坏3", L"崩坏三", L"honkai impact",
    L"崩坏星穹铁道", L"崩坏：星穹铁道", L"星穹铁道", L"honkai star rail", L"绝区零", L"zenless zone zero", L"zzz",
    L"鸣潮", L"wuthering waves", L"魔兽世界", L"world of warcraft", L"魔兽争霸", L"warcraft", L"炉石传说",
    L"hearthstone", L"守望先锋", L"overwatch", L"暗黑破坏神", L"diablo", L"风暴英雄",
    L"heroes of the storm", L"星际争霸", L"starcraft", L"反恐精英", L"counter-strike",
    L"counter strike", L"dota2", L"dota", L"刀塔", L"半条命", L"half-life", L"传送门", L"portal",
    L"求生之路", L"left 4 dead", L"侠盗猎车手", L"grand theft auto", L"gta5", L"荒野大镖客", L"red dead",
    L"赛博朋克", L"cyberpunk 2077", L"巫师3", L"the witcher", L"witcher", L"艾尔登法环", L"elden ring",
    L"只狼", L"sekiro", L"黑暗之魂", L"dark souls", L"血源诅咒", L"bloodborne", L"仁王", L"nioh", L"怪物猎人",
    L"monster hunter", L"生化危机", L"resident evil", L"鬼泣", L"devil may cry", L"古墓丽影",
    L"tomb raider", L"刺客信条", L"assassin's creed", L"assassins creed", L"孤岛惊魂", L"far cry",
    L"看门狗", L"watch dogs", L"全境封锁", L"the division", L"地平线", L"horizon zero dawn", L"极限竞速",
    L"forza", L"微软模拟飞行", L"flight simulator", L"城市天际线", L"cities skylines", L"模拟人生",
    L"the sims", L"文明6", L"civilization", L"全面战争", L"total war", L"博德之门", L"baldur's gate",
    L"博德之门3", L"流放之路", L"path of exile", L"无人深空", L"no man's sky", L"深海迷航", L"subnautica",
    L"饥荒", L"don't starve", L"星露谷物语", L"stardew valley", L"泰拉瑞亚", L"terraria", L"我的世界",
    L"minecraft", L"迷你世界", L"roblox", L"罗布乐思", L"植物大战僵尸", L"plants vs zombies", L"愤怒的小鸟",
    L"angry birds", L"空洞骑士", L"hollow knight", L"蔚蓝", L"celeste", L"茶杯头", L"cuphead", L"死亡细胞",
    L"dead cells", L"哈迪斯", L"hades", L"杀戮尖塔", L"slay the spire", L"最终幻想", L"final fantasy",
    L"勇者斗恶龙", L"dragon quest", L"街头霸王", L"street fighter", L"铁拳", L"tekken", L"拳皇",
    L"king of fighters", L"真人快打", L"mortal kombat", L"实况足球", L"efootball", L"极品飞车",
    L"need for speed", L"神力科莎", L"assetto corsa", L"欧洲卡车模拟", L"euro truck simulator",
    L"美国卡车模拟", L"模拟农场", L"farming simulator", L"apex英雄", L"apex legends", L"堡垒之夜", L"fortnite",
    L"彩虹六号", L"rainbow six", L"战地", L"battlefield", L"使命召唤", L"call of duty", L"现代战争",
    L"modern warfare", L"战区", L"warzone", L"仙剑奇侠传", L"轩辕剑", L"古剑奇谭", L"三国志", L"三国群英传", L"三国杀",
    L"侠客风云传", L"河洛群侠传", L"武侠", L"修仙", L"剑侠", L"太吾绘卷", L"中国式家长", L"隐形守护者", L"烟火", L"纸嫁衣",
    L"戴森球计划", L"雷电模拟器", L"雷电", L"ldplayer", L"夜神模拟器", L"夜神", L"noxplayer", L"mumu模拟器", L"mumu",
    L"逍遥安卓", L"逍遥模拟器", L"memu", L"蓝叠", L"bluestacks", L"腾讯手游助手", L"手游助手", L"gameloop",
    L"安卓模拟器", L"ppsspp", L"dolphin", L"citra", L"yuzu", L"ryujinx", L"rpcs3", L"pcsx2",
    L"cemu", L"desmume", L"mgba", L"snes9x", L"retroarch", L"mame", L"fceux", L"xenia", L"模拟器",
    L"黑神话悟空", L"黑神话", L"black myth wukong", L"blackmythwukong", L"幻兽帕鲁", L"palworld", L"燕云十六声",
    L"where winds meet", L"三角洲行动", L"delta force", L"逃离塔科夫", L"escape from tarkov", L"tarkov",
    L"星际战甲", L"warframe", L"碧蓝档案", L"blue archive", L"绝地潜兵", L"helldivers", L"七日世界",
    L"once human", L"致命公司", L"lethal company", L"英灵神殿", L"valheim", L"霍格沃兹之遗",
    L"hogwarts legacy", L"原子之心", L"atomic heart", L"卧龙苍天陨落", L"wo long", L"匹诺曹的谎言",
    L"lies of p", L"遗迹2", L"remnant 2", L"暗黑破坏神", L"diablo", L"守望先锋", L"overwatch", L"漫威争锋",
    L"marvel rivals", L"流放之路2", L"path of exile 2", L"禁闭求生", L"grounded", L"沙威玛传奇", L"沙威玛",
    L"金铲铲之战", L"金铲铲", L"蛋仔派对", L"元梦之星", L"暗区突围", L"arena breakout", L"萤火突击", L"逆战", L"天涯明月刀",
    L"天刀", L"剑网3", L"剑侠情缘", L"诛仙", L"武林外传", L"光遇", L"球球大作战", L"部落冲突", L"clash of clans",
    L"皇室战争", L"clash royale", L"rust", L"factorio", L"satisfactory", L"enshrouded",
    L"enshroud", L"baldur's gate 3", L"博德之门3", L"baldurs gate 3", L"星空", L"starfield", L"游戏",
    L"网游", L"单机游戏", L"端游", L"手游", L"公测", L"体验服", L"正式服", L"怀旧服", L"国际服", L"亚服", L"欧服", L"美服",
    L"台服", L"外服", L"国服", L"服务器", L"开服", L"礼包", L"副本", L"战令",
};
static const wchar_t* const kSoft3_TOKEN[] = {
    L"lol", L"tft", L"dnf", L"cf", L"wow", L"csgo", L"cs2", L"dota", L"pubg", L"apex", L"r6",
    L"cod", L"gta", L"gta5", L"nfs", L"kof", L"pes", L"fifa", L"pvz", L"poe", L"ark", L"wot",
    L"wt", L"sc2", L"hs", L"ow", L"ff14", L"ffxiv", L"wz", L"rdr2", L"2k", L"nba2k", L"mhw",
    L"mhr", L"dmz", L"yuzu", L"nox", L"mumu", L"gba", L"nds", L"psp", L"ps2", L"ps3", L"wii",
    L"switch", L"3ds", L"rpcs3", L"pcsx2", L"cemu", L"mgba", L"vba",
};
static const wchar_t* const kSoft3_PROD[] = {
    L"valve", L"valve corporation", L"steam", L"blizzard entertainment", L"blizzard",
    L"riot games", L"tencent games", L"腾讯游戏", L"epic games", L"ubisoft",
    L"ubisoft entertainment", L"electronic arts", L"activision", L"activision blizzard",
    L"bethesda softworks", L"rockstar games", L"cd projekt", L"cd projekt red",
    L"bandai namco", L"capcom", L"konami", L"square enix", L"sega", L"koei", L"光荣特库摩",
    L"fromsoftware", L"mihoyo", L"miHoYo", L"米哈游", L"hoyoverse", L"cognosphere",
    L"netease games", L"网易游戏", L"雷火", L"盛趣游戏", L"完美世界", L"西山居", L"巨人网络", L"世纪天成", L"nexon",
    L"neowiz", L"wargaming", L"gaijin", L"digital extremes", L"bungie", L"devolver digital",
    L"paradox interactive", L"2k games", L"take-two", L"focus home", L"deep silver",
    L"thq nordic", L"warhorse", L"larian studios", L"hypergryph", L"鹰角网络", L"库洛游戏", L"散爆网络",
    L"勇仕网络", L"拳头", L"supercell", L"mojang", L"microsoft studios", L"xbox game studios",
    L"ldplayer", L"nox limited", L"bluestacks", L"gameloop",
};
static const wchar_t* const kSoft3_PATH[] = {
    L"steamapps", L"steamlibrary", L"\\steam\\", L"epic games", L"\\wegame", L"riot games",
    L"battle.net", L"blizzard", L"ubisoft", L"uplay", L"gog galaxy", L"gog.com",
    L"rockstar games", L"origin games", L"ea games", L"xboxgames", L"bethesda.net",
    L"genshin impact", L"yuanshen", L"honkai", L"star rail", L"starrail", L"naraka", L"永劫无间",
    L"\\ldplayer", L"\\nox", L"\\mumu", L"\\bluestacks", L"\\gameloop", L"\\tencent\\wegame",
    L"\\riot", L"\\steam", L"games\\", L"\\games\\", L"minecraft", L"goggames", L"\\itch",
    L"\\paradox interactive", L"\\steamapps", L"\\wegameapps", L"-win64-shipping.exe",
    L"-shipping.exe",
};
static const wchar_t* const kSoft3_DIR[] = {
    L"games", L"game", L"游戏", L"单机游戏", L"pcgames", L"gamelibrary", L"gameslibrary", L"游戏库",
    L"我的游戏", L"游戏下载", L"games2", L"steamlibrary", L"steamapps", L"common", L"epicgames",
    L"wegameapps", L"xboxgames", L"gog games", L"riot games", L"games3", L"games1",
};
static const wchar_t* const kSoft3_EXCLUDE[] = {
    L"会议", L"办公", L"文档", L"浏览器", L"下载", L"网盘", L"剪辑", L"美化", L"输入法", L"杀毒", L"远程", L"音乐",
    L"视频", L"直播",
};

static const wchar_t* const kSoft4_EXE[] = {
    L"winword.exe", L"excel.exe", L"powerpnt.exe", L"outlook.exe", L"onenote.exe",
    L"msaccess.exe", L"visio.exe", L"winproj.exe", L"mspub.exe", L"wps.exe", L"wpspdf.exe",
    L"et.exe", L"wpp.exe", L"foxitreader.exe", L"foxitpdfreader.exe", L"foxitpdfeditor.exe",
    L"foxitpdf.exe", L"adobeacrobat.exe", L"acrobat.exe", L"acrord32.exe", L"notion.exe",
    L"office.exe", L"wemeet.exe", L"voov.exe", L"zoom.exe", L"teams.exe", L"ms-teams.exe",
    L"webex.exe", L"sumatrapdf.exe", L"pdf24.exe", L"pdfsam.exe",
};
static const wchar_t* const kSoft4_NAME[] = {
    L"microsoft word", L"word", L"excel", L"powerpoint", L"outlook", L"onenote", L"access",
    L"visio", L"project", L"publisher", L"microsoft office", L"office 365", L"microsoft 365",
    L"wps office", L"wps文字", L"wps表格", L"wps演示", L"wps pdf", L"金山文档", L"金山pdf", L"pdf阅读器",
    L"pdf编辑器", L"foxit", L"福昕", L"福昕pdf", L"acrobat", L"adobe acrobat", L"notion", L"腾讯会议",
    L"tencent meeting", L"voov meeting", L"zoom", L"webex", L"microsoft teams", L"teams会议",
    L"会议", L"办公", L"文字处理", L"电子表格", L"幻灯片", L"演示文稿", L"文档处理", L"报表", L"台账", L"考勤", L"排班",
    L"发票", L"报销", L"同花顺", L"东方财富", L"通达信", L"大智慧", L"雪球", L"富途", L"老虎证券", L"涨乐", L"证券", L"炒股",
    L"期货", L"行情", L"财务", L"记账", L"报税", L"sumatra pdf", L"pdf24", L"签章", L"电子签章",
};
static const wchar_t* const kSoft4_TOKEN[] = {
    L"wps", L"pdf", L"erp", L"crm", L"oa", L"hr",
};
static const wchar_t* const kSoft4_PROD[] = {
    L"microsoft word", L"microsoft excel", L"microsoft powerpoint", L"microsoft office",
    L"microsoft outlook", L"microsoft onenote", L"microsoft visio", L"microsoft teams",
    L"kingsoft", L"金山办公", L"wps office", L"foxit", L"foxit software", L"adobe acrobat",
    L"notion labs", L"notion", L"tencent meeting", L"zoom video", L"zoom communications",
    L"cisco webex", L"同花顺", L"东方财富",
};
static const wchar_t* const kSoft4_PATH[] = {
    L"\\microsoft office", L"\\wps", L"\\kingsoft", L"\\foxit", L"\\adobe\\acrobat",
    L"\\notion", L"\\wemeet", L"\\tencent\\wemeet", L"\\zoom", L"\\webex", L"\\teams",
    L"\\同花顺", L"\\东方财富",
};
static const wchar_t* const kSoft4_DIR[] = { L"" };
static const wchar_t* const kSoft4_EXCLUDE[] = {
    L"游戏", L"播放器", L"下载", L"网盘", L"音乐", L"视频",
};

static const wchar_t* const kSoft5_EXE[] = {
    L"code.exe", L"vscode.exe", L"pycharm64.exe", L"pycharm.exe", L"idea64.exe", L"idea.exe",
    L"studio64.exe", L"androidstudio64.exe", L"android studio.exe", L"notepad++.exe",
    L"sublime_text.exe", L"sublime.exe", L"atom.exe", L"vim.exe", L"gvim.exe", L"nvim.exe",
    L"git.exe", L"git-bash.exe", L"gitk.exe", L"putty.exe", L"xshell.exe", L"xftp.exe",
    L"securecrt.exe", L"navicat.exe", L"sqldeveloper.exe", L"python.exe", L"pythonw.exe",
    L"anaconda.exe", L"winscp.exe", L"typora.exe", L"docker.exe", L"docker desktop.exe",
    L"vmware.exe", L"vmwareplayer.exe", L"virtualbox.exe", L"virtualboxvm.exe", L"postman.exe",
    L"insomnia.exe", L"apifox.exe", L"jetbrains.exe", L"webstorm64.exe", L"goland64.exe",
    L"datagrip64.exe", L"clion64.exe", L"rider64.exe", L"phpstorm64.exe", L"rubymine64.exe",
    L"ssms.exe", L"sqlserver.exe", L"mysql.exe", L"dbeaver.exe", L"heidisql.exe",
    L"eclipse.exe", L"x64dbg.exe", L"x32dbg.exe", L"ollydbg.exe", L"wireshark.exe",
    L"fiddler.exe", L"charles.exe", L"node.exe", L"npm.exe", L"java.exe", L"javaw.exe",
    L"javac.exe", L"dotnet.exe", L"msbuild.exe", L"cmake.exe", L"adb.exe", L"nginx.exe",
    L"redis-server.exe", L"mongod.exe", L"pgadmin4.exe", L"cursor.exe", L"trae.exe",
    L"windsurf.exe", L"ollama.exe", L"ollama app.exe", L"comfyui.exe", L"lmstudio.exe",
    L"cherry studio.exe", L"claude.exe", L"cherrystudio.exe", L"cherry-studio.exe",
    L"kiro.exe", L"opencode.exe", L"xterminal.exe", L"workbuddy.exe", L"codebuddy.exe",
    L"wsl.exe", L"ubuntu.exe", L"mobaxterm.exe", L"termius.exe", L"tabby.exe",
    L"windows terminal.exe", L"cmder.exe", L"conemu.exe", L"hyper.exe",
};
static const wchar_t* const kSoft5_NAME[] = {
    L"visual studio", L"vscode", L"visual studio code", L"pycharm", L"intellij", L"idea",
    L"webstorm", L"goland", L"datagrip", L"clion", L"rider", L"phpstorm", L"rubymine",
    L"jetbrains", L"android studio", L"notepad++", L"sublime text", L"atom", L"vim", L"neovim",
    L"emacs", L"开发", L"开发者", L"编程", L"写代码", L"代码", L"编译", L"编译器", L"调试", L"集成开发环境", L"sdk",
    L"jdk", L"jre", L"git", L"github", L"gitlab", L"gitee", L"svn", L"版本控制", L"docker", L"容器",
    L"kubernetes", L"k8s", L"虚拟机", L"vmware", L"virtualbox", L"wsl", L"ubuntu", L"centos",
    L"debian", L"linux", L"postman", L"apifox", L"接口调试", L"数据库", L"database", L"sql", L"mysql",
    L"postgresql", L"redis", L"mongodb", L"oracle", L"sqlite", L"navicat", L"dbeaver",
    L"jupyter", L"anaconda", L"conda", L"python", L"node.js", L"nodejs", L"npm", L"yarn",
    L"pnpm", L"java", L"spring", L"django", L"flask", L"react", L"vue", L"angular", L"前端",
    L"后端", L"全栈", L"抓包", L"wireshark", L"fiddler", L"charles", L"逆向", L"反汇编", L"x64dbg",
    L"命令行", L"终端", L"terminal", L"shell", L"bash", L"mobaxterm", L"chatgpt", L"openai",
    L"claude", L"anthropic", L"gemini", L"deepseek", L"豆包", L"kimi", L"通义千问", L"通义", L"千问",
    L"文心一言", L"文心", L"智谱", L"清言", L"grok", L"copilot", L"github copilot", L"cursor", L"trae",
    L"windsurf", L"codeium", L"通义灵码", L"灵码", L"codebuddy", L"workbuddy", L"ollama", L"comfyui",
    L"stable diffusion", L"midjourney", L"大模型", L"模型", L"llm", L"ai助手", L"ai 助手", L"ai聊天",
    L"人工智能", L"智能体", L"agent", L"提示词", L"perplexity", L"秘塔", L"纳米ai", L"monica", L"沉浸式翻译",
    L"lm studio", L"cherry studio", L"opencode", L"kiro", L"xterminal", L"cc switch",
    L"omniroute", L"openclaw", L"hermes", L"dsh", L"本地模型", L"模型管理", L"api中继", L"chatbox",
    L"chatbox ai", L"nextchat", L"lobechat", L"dify", L"ragflow", L"绘世", L"绘世启动器", L"sd-webui",
    L"stable diffusion webui", L"webui", L"fooocus", L"invokeai", L"novelai", L"kohya",
    L"comfy", L"ai绘图", L"ai绘画", L"ai 绘画", L"flux", L"lora训练", L"炼丹", L"liblib", L"哩布", L"吐司",
    L"模型训练", L"lora", L"controlnet", L"fooocus", L"janus", L"kolors", L"hunyuan", L"混元", L"即梦",
    L"可灵",
};
static const wchar_t* const kSoft5_TOKEN[] = {
    L"ide", L"git", L"api", L"sdk", L"sql", L"ai", L"llm", L"k8s", L"ssh", L"npm", L"vue",
    L"go", L"c++",
};
static const wchar_t* const kSoft5_PROD[] = {
    L"microsoft visual studio", L"microsoft vs code", L"visual studio code", L"jetbrains",
    L"pycharm", L"intellij idea", L"docker inc", L"docker", L"oracle corporation", L"mongodb",
    L"cursor", L"cursor ai", L"anthropic", L"openai", L"deepseek", L"github copilot",
    L"git for windows", L"ollama", L"comfyui", L"lm studio", L"cherry studio", L"sourcegraph",
    L"microsoft terminal", L"windows terminal", L"notepad++ team",
};
static const wchar_t* const kSoft5_PATH[] = {
    L"\\microsoft vs code", L"\\jetbrains", L"\\pycharm", L"\\intellij", L"\\android studio",
    L"\\docker", L"\\oracle", L"\\postman", L"\\git", L"\\python", L"\\nodejs", L"\\ollama",
    L"\\comfyui", L"\\cursor", L"\\lm studio", L"\\cherry studio", L"\\github", L"\\anaconda",
    L"\\miniconda", L"\\rustup", L"\\sd-webui", L"\\stable diffusion", L"\\fooocus",
    L"\\comfyui-liao",
};
static const wchar_t* const kSoft5_DIR[] = { L"" };
static const wchar_t* const kSoft5_EXCLUDE[] = {
    L"游戏", L"下载", L"网盘", L"播放器", L"会议",
};

static const wchar_t* const kSoft6_EXE[] = {
    L"taskmgr.exe", L"cmd.exe", L"powershell.exe", L"pwsh.exe", L"control.exe", L"regedit.exe",
    L"msconfig.exe", L"cleanmgr.exe", L"defrag.exe", L"explorer.exe", L"winrar.exe",
    L"rar.exe", L"7zfm.exe", L"7zg.exe", L"bandizip.exe", L"360zip.exe", L"haozip.exe",
    L"geek.exe", L"autoruns.exe", L"everything.exe", L"ccleaner.exe", L"todesk.exe",
    L"sunloginclient.exe", L"teamviewer.exe", L"gameviewer.exe", L"winhex.exe", L"hxd.exe",
    L"mspaint.exe", L"snippingtool.exe", L"rstrui.exe", L"diskmgmt.exe", L"devmgmt.exe",
    L"mmc.exe", L"eventvwr.exe", L"perfmon.exe", L"resmon.exe", L"dxdiag.exe",
    L"wallpaper64.exe", L"wallpaper32.exe", L"wallpaper engine.exe", L"hipsdaemon.exe",
    L"usysdiag.exe", L"360ts.exe", L"360safe.exe", L"360sd.exe", L"diskgenius.exe",
    L"分区助手.exe", L"aida64.exe", L"cpu-z.exe", L"gpu-z.exe", L"hwinfo64.exe", L"furmark.exe",
    L"speccy.exe", L"spacesniffer.exe", L"treesizefree.exe", L"wiztree.exe", L"snipaste.exe",
    L"picpick.exe", L"sharex.exe", L"ultraiso.exe", L"rufus.exe", L"ventoy.exe",
};
static const wchar_t* const kSoft6_NAME[] = {
    L"任务管理器", L"命令提示符", L"cmd", L"powershell", L"控制面板", L"注册表", L"设备管理器", L"磁盘管理", L"系统信息",
    L"资源监视器", L"事件查看器", L"系统配置", L"磁盘碎片整理", L"系统还原", L"dxdiag", L"压缩", L"解压", L"压缩软件", L"解压缩",
    L"winrar", L"rar", L"7-zip", L"7zip", L"bandizip", L"360压缩", L"好压", L"haozip", L"zip",
    L"驱动", L"驱动精灵", L"驱动总裁", L"驱动人生", L"驱动管理", L"硬件", L"硬件检测", L"aida64", L"cpu-z", L"gpu-z",
    L"hwinfo", L"鲁大师", L"优化", L"清理", L"垃圾清理", L"系统清理", L"ccleaner", L"磁盘分析", L"everything",
    L"文件搜索", L"diskgenius", L"分区助手", L"分区", L"磁盘", L"硬盘", L"固态", L"ultraiso", L"软碟通", L"刻录",
    L"启动盘", L"rufus", L"ventoy", L"重装", L"pe工具箱", L"远程控制", L"远程协助", L"远程桌面", L"todesk", L"向日葵",
    L"sunlogin", L"teamviewer", L"gameviewer", L"uu远程", L"anydesk", L"rustdesk", L"parsec",
    L"截图", L"截图工具", L"画图", L"便签", L"便笺", L"剪贴板", L"贴边", L"壁纸", L"桌面美化", L"wallpaper engine",
    L"动态壁纸", L"主题", L"输入法", L"搜狗输入法", L"百度输入法", L"微软拼音", L"qq输入法", L"讯飞输入法", L"五笔", L"手心输入法",
    L"拼音", L"输入", L"安全卫士", L"杀毒", L"杀毒软件", L"木马", L"防火墙", L"病毒", L"360安全卫士", L"360杀毒", L"火绒",
    L"火绒安全", L"huorong", L"卡巴斯基", L"kaspersky", L"avast", L"avg", L"mcafee", L"迈克菲", L"norton",
    L"诺顿", L"bitdefender", L"malwarebytes", L"windows defender", L"安全中心", L"windows 安全中心",
    L"hips", L"主动防御", L"geforce experience", L"nvidia", L"英伟达", L"显卡驱动", L"amd software",
    L"adrenalin", L"显卡", L"控制面板nvidia", L"physx", L"cuda", L"卸载", L"geek uninstaller", L"软件管理",
    L"系统工具", L"系统维护",
};
static const wchar_t* const kSoft6_TOKEN[] = {
    L"rar", L"zip", L"pe", L"dns", L"ip",
};
static const wchar_t* const kSoft6_PROD[] = {
    L"winrar", L"win.rar", L"7-zip", L"igor pavlov", L"bandizip", L"360", L"360.cn",
    L"360安全中心", L"奇虎", L"火绒", L"huorong", L"everything", L"voidtools", L"teamviewer",
    L"todesk", L"向日葵", L"shenzhen", L"nvidia", L"nvidia corporation",
    L"advanced micro devices", L"diskgenius", L"auslogics", L"piriform", L"ccleaner",
    L"snipaste", L"搜狗输入法", L"sogou", L"百度输入法", L"microsoft 输入法",
};
static const wchar_t* const kSoft6_PATH[] = {
    L"\\winrar", L"\\7-zip", L"\\everything", L"\\todesk", L"\\teamviewer", L"\\huorong",
    L"\\360", L"\\360safe", L"\\nvidia", L"\\nvidia corporation", L"\\diskgenius",
    L"\\snipaste", L"\\ultraiso", L"\\wallpaper", L"\\sogouinput", L"\\rustdesk", L"\\anydesk",
    L"\\geek",
};
static const wchar_t* const kSoft6_DIR[] = { L"" };
static const wchar_t* const kSoft6_EXCLUDE[] = {
    L"游戏", L"下载", L"网盘", L"音乐", L"视频", L"剪辑", L"设计",
};

static const wchar_t* const kSoft7_EXE[] = {
    L"photoshop.exe", L"illustrator.exe", L"premiere.exe", L"afterfx.exe", L"mediaencoder.exe",
    L"bridge.exe", L"lightroom.exe", L"photoshop2023.exe", L"photoshop2024.exe",
    L"photoshop2025.exe", L"illustrator2023.exe", L"illustrator2024.exe", L"paintdotnet.exe",
    L"paint.net.exe", L"gimp.exe", L"gimp-2.10.exe", L"inkscape.exe", L"coreldraw.exe",
    L"c4d.exe", L"cinema 4d.exe", L"blender.exe", L"keyshot.exe", L"figma.exe", L"axure.exe",
    L"xmind.exe", L"mindmaster.exe", L"krita.exe", L"sketchup.exe", L"autocad.exe",
    L"3dsmax.exe", L"shotcut.exe", L"davinciresolve.exe", L"resolve.exe", L"vegaspro.exe",
    L"unity.exe", L"unity hub.exe", L"unrealeditor.exe", L"crealityprint.exe",
    L"creality print.exe", L"cura.exe", L"ultimakercura.exe", L"orcaslicer.exe",
    L"prusaslicer.exe", L"bambustudio.exe", L"bambu studio.exe", L"jianyingpro.exe",
    L"capcut.exe", L"canva.exe", L"稿定设计.exe", L"美图秀秀.exe", L"sai.exe", L"sai2.exe",
};
static const wchar_t* const kSoft7_NAME[] = {
    L"photoshop", L"illustrator", L"premiere", L"premiere pro", L"after effects",
    L"aftereffects", L"media encoder", L"lightroom", L"bridge", L"adobe", L"设计", L"平面设计",
    L"ui设计", L"视觉设计", L"绘图", L"绘画", L"插画", L"板绘", L"gimp", L"inkscape", L"blender", L"c4d",
    L"cinema 4d", L"三维", L"3d建模", L"建模", L"渲染", L"keyshot", L"3d打印", L"切片软件", L"slicer",
    L"creality", L"创想三维", L"bambu", L"拓竹", L"prusa", L"ultimaker", L"cura", L"figma", L"axure",
    L"原型", L"思维导图", L"xmind", L"脑图", L"mindmaster", L"cad", L"autocad", L"sketchup", L"草图大师",
    L"3ds max", L"3dsmax", L"coreldraw", L"vectornator", L"krita", L"sai", L"视频剪辑", L"剪辑",
    L"剪映", L"必剪", L"capcut", L"达芬奇", L"davinci resolve", L"vegas", L"shotcut", L"影视后期", L"后期",
    L"特效", L"合成", L"调色", L"美图", L"修图", L"p图", L"图片处理", L"抠图", L"水印", L"批量改图", L"图片压缩",
    L"unity", L"unity hub", L"unreal", L"虚幻引擎", L"游戏引擎", L"canva", L"稿定设计", L"创客贴", L"海报",
    L"logo", L"字体", L"字体管理", L"取色", L"截图设计",
};
static const wchar_t* const kSoft7_TOKEN[] = {
    L"cad", L"3d", L"ui", L"ux", L"4d", L"max",
};
static const wchar_t* const kSoft7_PROD[] = {
    L"adobe", L"adobe photoshop", L"adobe illustrator", L"adobe premiere",
    L"adobe after effects", L"adobe systems", L"blender foundation", L"maxon", L"cinema 4d",
    L"autodesk", L"corel", L"coreldraw", L"creality", L"ultimaker", L"prusa research",
    L"da vinci resolve", L"blackmagic design", L"capcut", L"剪映", L"bambu lab", L"figma",
    L"unity technologies", L"epic games unreal", L"xmind",
};
static const wchar_t* const kSoft7_PATH[] = {
    L"\\adobe", L"\\blender", L"\\maxon", L"\\autodesk", L"\\corel", L"\\ultimaker cura",
    L"\\bambu studio", L"\\creality", L"\\prusa3d", L"\\figma", L"\\unity", L"\\xmind",
    L"\\capcut", L"\\jianying",
};
static const wchar_t* const kSoft7_DIR[] = { L"" };
static const wchar_t* const kSoft7_EXCLUDE[] = {
    L"游戏", L"下载", L"网盘", L"播放器", L"音乐", L"会议", L"文档",
};

static const wchar_t* const kSoft8_EXE[] = {
    L"thunder.exe", L"xunlei.exe", L"qbittorrent.exe", L"utorrent.exe", L"bittorrent.exe",
    L"transmission.exe", L"idman.exe", L"aria2c.exe", L"quark.exe", L"adrive.exe",
    L"aliyundrive.exe", L"baidunetdisk.exe", L"baiduyunguanjia.exe", L"onedrive.exe",
    L"115br.exe", L"pikpak.exe", L"motrix.exe", L"fdm.exe", L"eagleget.exe", L"bitcomet.exe",
    L"迅雷.exe", L"夸克网盘.exe", L"alist.exe",
};
static const wchar_t* const kSoft8_NAME[] = {
    L"迅雷", L"thunder", L"xunlei", L"下载器", L"下载工具", L"下载管理", L"bt下载", L"bt种子", L"种子", L"磁力",
    L"磁力链接", L"比特彗星", L"bitcomet", L"qbittorrent", L"qbittorrent enhanced", L"utorrent",
    L"transmission", L"网盘", L"云盘", L"云盘客户端", L"夸克", L"quark", L"阿里云盘", L"aliyun drive",
    L"阿里网盘", L"百度网盘", L"百度云", L"baiduyun", L"onedrive", L"115网盘", L"115", L"pikpak", L"motrix",
    L"idm", L"internet download manager", L"下载", L"aria2", L"xdown", L"天翼云盘", L"和彩云", L"坚果云",
    L"jianguoyun", L"dropbox", L"google drive", L"同步盘", L"alist", L"离线下载",
};
static const wchar_t* const kSoft8_TOKEN[] = {
    L"bt", L"idm", L"pt", L"pan", L"115",
};
static const wchar_t* const kSoft8_PROD[] = {
    L"thunder network", L"迅雷", L"xunlei", L"bitcomet", L"utorrent", L"bittorrent",
    L"qbittorrent", L"internet download manager", L"tonec", L"阿里云盘", L"百度网盘", L"quark", L"夸克",
    L"dropbox",
};
static const wchar_t* const kSoft8_PATH[] = {
    L"\\thunder", L"\\xunlei", L"\\qbittorrent", L"\\baidunetdisk", L"\\aliyundrive",
    L"\\quark", L"\\onedrive", L"\\motrix", L"\\bitcomet", L"\\utorrent", L"\\115",
    L"\\jianguoyun", L"\\dropbox",
};
static const wchar_t* const kSoft8_DIR[] = { L"" };
static const wchar_t* const kSoft8_EXCLUDE[] = {
    L"游戏", L"浏览器", L"播放器", L"会议", L"设计",
};

static const wchar_t* const kSoft9_EXE[] = {
    L"v2rayn.exe", L"clash.exe", L"clash for windows.exe", L"clashforwindows.exe",
    L"clash-verge.exe", L"clashverge.exe", L"flclash.exe", L"karing.exe", L"nekoray.exe",
    L"sing-box.exe", L"singbox.exe", L"mihomo.exe", L"v2ray.exe", L"xray.exe",
    L"wireguard.exe", L"openvpn.exe", L"openvpn-gui.exe", L"gateway.exe", L"frp.exe",
    L"frpc.exe", L"frps.exe", L"filezilla.exe", L"winbox.exe", L"zerotier.exe",
    L"zerotier_one.exe", L"tailscale.exe", L"natapp.exe",
};
static const wchar_t* const kSoft9_NAME[] = {
    L"v2ray", L"v2rayn", L"clash", L"clash for windows", L"clash verge", L"flclash", L"karing",
    L"nekoray", L"sing-box", L"singbox", L"mihomo", L"xray", L"代理", L"科学上网", L"梯子", L"翻墙",
    L"机场", L"节点", L"订阅", L"分流", L"规则组", L"vpn", L"wireguard", L"openvpn", L"内网穿透", L"端口映射",
    L"frp", L"natapp", L"花生壳", L"动态域名", L"ddns", L"网络工具", L"网络诊断", L"网络测速", L"网速测试", L"ping",
    L"tracert", L"路由追踪", L"网络监控", L"带宽", L"流量监控", L"zerotier", L"tailscale", L"组网", L"异地组网",
    L"虚拟局域网", L"filezilla", L"ftp工具", L"winbox", L"路由器管理", L"网络加速器", L"网络修复", L"网络重置", L"dns",
};
static const wchar_t* const kSoft9_TOKEN[] = {
    L"vpn", L"ftp", L"dns", L"nat", L"ip", L"p2p",
};
static const wchar_t* const kSoft9_PROD[] = {
    L"v2ray", L"clash", L"clash for windows", L"sing-box", L"mihomo", L"xray", L"wireguard",
    L"openvpn", L"zerotier", L"tailscale", L"filezilla", L"mikrotik", L"proxy", L"代理",
};
static const wchar_t* const kSoft9_PATH[] = {
    L"\\clash", L"\\v2ray", L"\\sing-box", L"\\mihomo", L"\\nekoray", L"\\flclash",
    L"\\karing", L"\\wireguard", L"\\openvpn", L"\\zerotier", L"\\tailscale", L"\\filezilla",
};
static const wchar_t* const kSoft9_DIR[] = { L"" };
static const wchar_t* const kSoft9_EXCLUDE[] = {
    L"游戏", L"下载", L"网盘", L"播放器", L"浏览器",
};

static const wchar_t* const kSoft10_EXE[] = {
    L"notepad.exe", L"notepad2.exe", L"typora.exe", L"obsidian.exe", L"evernote.exe",
    L"印象笔记.exe", L"wiz.exe", L"eudic.exe", L"有道词典.exe", L"金山词霸.exe", L"anki.exe",
    L"calibre.exe",
};
static const wchar_t* const kSoft10_NAME[] = {
    L"obsidian", L"印象笔记", L"evernote", L"为知笔记", L"有道笔记", L"语雀", L"文档", L"资料", L"说明", L"readme",
    L"手册", L"指南", L"教程", L"报告", L"简历", L"笔记", L"备忘录", L"备忘", L"电子书", L"阅读器", L"词典", L"字典",
    L"翻译", L"有道词典", L"金山词霸", L"欧路词典", L"eudic", L"背单词", L"单词", L"学习", L"课程", L"课堂", L"网课",
    L"题库", L"知网", L"cnki", L"论文", L"期刊", L"文献", L"calibre", L"epub", L"pdf书", L"教科书", L"教材",
    L"考研", L"英语", L"雅思", L"托福", L"词典工具", L"翻译软件", L"同传", L"字幕",
};
static const wchar_t* const kSoft10_TOKEN[] = {
    L"doc", L"txt", L"anki", L"epub",
};
static const wchar_t* const kSoft10_PROD[] = {
    L"obsidian", L"evernote", L"notion", L"typora", L"youdao", L"有道", L"金山词霸", L"eudic",
    L"calibre", L"anki",
};
static const wchar_t* const kSoft10_PATH[] = {
    L"\\obsidian", L"\\evernote", L"\\typora", L"\\calibre", L"\\anki", L"\\eudic",
    L"\\youdao",
};
static const wchar_t* const kSoft10_DIR[] = { L"" };
static const wchar_t* const kSoft10_EXCLUDE[] = {
    L"游戏", L"下载", L"网盘", L"播放器", L"压缩", L"驱动",
};

inline const RuleCatData kSoftlib[] = {
    { L"browser", L"", L"", L"", kSoft0_EXE, 26, kSoft0_NAME, 34, kSoft0_TOKEN, 0, kSoft0_PROD, 19, kSoft0_PATH, 16, kSoft0_DIR, 0, kSoft0_EXCLUDE, 3 },
    { L"chat", L"", L"", L"", kSoft1_EXE, 24, kSoft1_NAME, 39, kSoft1_TOKEN, 3, kSoft1_PROD, 18, kSoft1_PATH, 13, kSoft1_DIR, 0, kSoft1_EXCLUDE, 8 },
    { L"media", L"", L"", L"", kSoft2_EXE, 46, kSoft2_NAME, 76, kSoft2_TOKEN, 5, kSoft2_PROD, 24, kSoft2_PATH, 17, kSoft2_DIR, 0, kSoft2_EXCLUDE, 5 },
    { L"game", L"", L"", L"", kSoft3_EXE, 222, kSoft3_NAME, 445, kSoft3_TOKEN, 51, kSoft3_PROD, 68, kSoft3_PATH, 42, kSoft3_DIR, 21, kSoft3_EXCLUDE, 14 },
    { L"office", L"", L"", L"", kSoft4_EXE, 31, kSoft4_NAME, 67, kSoft4_TOKEN, 6, kSoft4_PROD, 22, kSoft4_PATH, 13, kSoft4_DIR, 0, kSoft4_EXCLUDE, 6 },
    { L"dev", L"", L"", L"", kSoft5_EXE, 97, kSoft5_NAME, 190, kSoft5_TOKEN, 13, kSoft5_PROD, 25, kSoft5_PATH, 24, kSoft5_DIR, 0, kSoft5_EXCLUDE, 5 },
    { L"sys", L"", L"", L"", kSoft6_EXE, 62, kSoft6_NAME, 137, kSoft6_TOKEN, 5, kSoft6_PROD, 29, kSoft6_PATH, 18, kSoft6_DIR, 0, kSoft6_EXCLUDE, 7 },
    { L"design", L"", L"", L"", kSoft7_EXE, 52, kSoft7_NAME, 91, kSoft7_TOKEN, 6, kSoft7_PROD, 24, kSoft7_PATH, 14, kSoft7_DIR, 0, kSoft7_EXCLUDE, 7 },
    { L"download", L"", L"", L"", kSoft8_EXE, 23, kSoft8_NAME, 47, kSoft8_TOKEN, 5, kSoft8_PROD, 14, kSoft8_PATH, 13, kSoft8_DIR, 0, kSoft8_EXCLUDE, 5 },
    { L"network", L"", L"", L"", kSoft9_EXE, 27, kSoft9_NAME, 54, kSoft9_TOKEN, 6, kSoft9_PROD, 14, kSoft9_PATH, 12, kSoft9_DIR, 0, kSoft9_EXCLUDE, 5 },
    { L"docs", L"", L"", L"", kSoft10_EXE, 12, kSoft10_NAME, 52, kSoft10_TOKEN, 4, kSoft10_PROD, 10, kSoft10_PATH, 7, kSoft10_DIR, 0, kSoft10_EXCLUDE, 6 },
};
inline const int kSoftlibCount = 11;

static const wchar_t* const kSeed0_EXE[] = {
    L"chrome.exe", L"msedge.exe", L"firefox.exe", L"brave.exe", L"opera.exe", L"360chrome.exe",
    L"sogouexplorer.exe", L"liebao.exe", L"qqbrowser.exe", L"iexplore.exe", L"vivaldi.exe",
    L"centbrowser.exe", L"tor.exe",
};
static const wchar_t* const kSeed0_NAME[] = {
    L"chrome", L"edge", L"firefox", L"浏览器", L"火狐", L"opera", L"brave", L"搜狗浏览器", L"360浏览器",
    L"猎豹", L"遨游", L"chromium",
};
static const wchar_t* const kSeed0_PROD[] = {
    L"chrome", L"edge", L"firefox", L"browser", L"浏览器",
};

static const wchar_t* const kSeed1_EXE[] = {
    L"wechat.exe", L"weixin.exe", L"qq.exe", L"tim.exe", L"dingtalk.exe", L"feixin.exe",
    L"whatsapp.exe", L"telegram.exe", L"discord.exe", L"slack.exe", L"企业微信.exe",
    L"wechatweb.exe",
};
static const wchar_t* const kSeed1_NAME[] = {
    L"微信", L"wechat", L"weixin", L"qq", L"tim", L"钉钉", L"dingtalk", L"企业微信", L"telegram",
    L"discord", L"whatsapp", L"飞书", L"feishu", L"lark", L"阿里旺旺", L"skype",
};
static const wchar_t* const kSeed1_PROD[] = {
    L"wechat", L"weixin", L"qq", L"tim", L"dingtalk", L"telegram", L"discord", L"whatsapp",
    L"通讯", L"im",
};

static const wchar_t* const kSeed2_EXE[] = {
    L"potplayer.exe", L"kmplayer.exe", L"vlc.exe", L"wmplayer.exe", L"mpv.exe", L"mpc-hc.exe",
    L"mpc-be.exe", L"youku.exe", L"iqiyi.exe", L"tencentvideo.exe", L"bilibili.exe",
    L"qqmusic.exe", L"cloudmusic.exe", L"foobar2000.exe", L"kugou.exe", L"kuwo.exe",
    L"spotify.exe", L"dandanplay.exe", L"pureset.exe", L"purecodec.exe", L"codec.exe",
    L"kmplayer64.exe",
};
static const wchar_t* const kSeed2_NAME[] = {
    L"播放器", L"potplayer", L"vlc", L"爱奇艺", L"iqiyi", L"优酷", L"youku", L"腾讯视频", L"bilibili",
    L"哔哩哔哩", L"网易云音乐", L"qq音乐", L"酷狗", L"foobar", L"spotify", L"视频", L"电影", L"music", L"media",
    L"完美解码", L"pot", L"media player", L"声", L"音频", L"电台", L"k歌",
};
static const wchar_t* const kSeed2_PROD[] = {
    L"player", L"播放", L"video", L"music", L"media", L"影视", L"codec", L"解码",
};

static const wchar_t* const kSeed3_EXE[] = {
    L"steam.exe", L"wegame.exe", L"epicgameslauncher.exe", L"battle.net.exe",
    L"leagueclient.exe", L"valorant.exe", L"origin.exe", L"galaxyclient.exe", L"uplay.exe",
    L"goggalaxy.exe", L"xboxapp.exe", L"gamelauncher.exe", L"genshinimpact.exe",
    L"yuanShen.exe", L"juejin.exe",
};
static const wchar_t* const kSeed3_NAME[] = {
    L"steam", L"游戏", L"game", L"英雄联盟", L"lol", L"wegame", L"王者荣耀", L"原神", L"genshin", L"epic",
    L"battle.net", L"战网", L"csgo", L"dota", L"minecraft", L"我的世界", L"模拟器", L"psp", L"nds",
    L"galgame",
};
static const wchar_t* const kSeed3_PROD[] = {
    L"game", L"游戏", L"launcher", L"启动器", L"steam", L"epic",
};

static const wchar_t* const kSeed4_EXE[] = {
    L"winword.exe", L"excel.exe", L"powerpnt.exe", L"outlook.exe", L"onenote.exe", L"wps.exe",
    L"wpspdf.exe", L"et.exe", L"wpp.exe", L"foxitreader.exe", L"adobeacrobat.exe",
    L"acrobat.exe", L"notion.exe", L"office.exe",
};
static const wchar_t* const kSeed4_NAME[] = {
    L"word", L"excel", L"powerpoint", L"outlook", L"onenote", L"wps", L"microsoft office",
    L"office", L"wpp", L"pdf", L"acrobat", L"foxit", L"notion", L"办公", L"幻灯片", L"wps文字",
    L"wps表格", L"wps演示", L"文档处理", L"电子表格",
};
static const wchar_t* const kSeed4_PROD[] = {
    L"microsoft word", L"microsoft excel", L"microsoft powerpoint", L"microsoft office",
    L"office", L"outlook", L"wps", L"acrobat", L"foxit", L"pdf",
};

static const wchar_t* const kSeed5_EXE[] = {
    L"code.exe", L"vscode.exe", L"pycharm64.exe", L"idea64.exe", L"studio64.exe",
    L"androidstudio.exe", L"notepad++.exe", L"sublime_text.exe", L"git.exe", L"putty.exe",
    L"xshell.exe", L"navicat.exe", L"sqldeveloper.exe", L"python.exe", L"anaconda.exe",
    L"winscp.exe", L"typora.exe", L"docker.exe", L"vmware.exe", L"virtualbox.exe",
    L"postman.exe", L"jetbrains.exe", L"webstorm64.exe", L"goland64.exe", L"datagrip64.exe",
    L"clion64.exe", L"sqlserver.exe", L"mysql.exe", L"dbeaver.exe", L"eclipse.exe",
    L"x64dbg.exe", L"ollydbg.exe", L"wireshark.exe", L"fiddler.exe", L"cherrystudio.exe",
    L"cherry-studio.exe", L"kiro.exe", L"lmstudio.exe", L"lm studio.exe", L"opencode.exe",
    L"claude.exe", L"xterminal.exe", L"cc-switch.exe", L"ccswitch.exe", L"omniroute.exe",
    L"workbuddy.exe",
};
static const wchar_t* const kSeed5_NAME[] = {
    L"visual studio", L"vscode", L"pycharm", L"intellij", L"idea", L"android studio",
    L"notepad++", L"sublime", L"开发", L"代码", L"编程", L"terminal", L"终端", L"git", L"github",
    L"navicat", L"docker", L"虚拟机", L"vmware", L"postman", L"数据库", L"database", L"sql",
    L"jupyter", L"anaconda", L"python", L"webstorm", L"goland", L"eclipse", L"wireshark",
    L"fiddler", L"编程工具", L"cherry studio", L"claude", L"ai助手", L"opencode", L"xterminal",
    L"cc switch", L"模型", L"llm", L"omniroute", L"workbuddy", L"lm studio", L"ai chat",
};
static const wchar_t* const kSeed5_PROD[] = {
    L"visual studio code", L"pycharm", L"intellij", L"jetbrains", L"android studio",
    L"notepad++", L"开发", L"studio", L"git", L"docker", L"cherry studio", L"claude", L"llm",
    L"ai",
};

static const wchar_t* const kSeed6_EXE[] = {
    L"taskmgr.exe", L"cmd.exe", L"powershell.exe", L"control.exe", L"regedit.exe",
    L"msconfig.exe", L"cleanmgr.exe", L"defrag.exe", L"devenv.exe", L"explorer.exe",
    L"winrar.exe", L"7zfm.exe", L"7z.exe", L"bandizip.exe", L"360se.exe", L"geek.exe",
    L"autoruns.exe", L"everything.exe", L"ccleaner.exe", L"todesk.exe", L"sunloginclient.exe",
    L"teamviewer.exe", L"gameviewer.exe", L"winhex.exe", L"hxd.exe", L"mspaint.exe",
    L"snippingtool.exe", L"driverstore.exe", L"drivergenius.exe", L"drivermaster.exe",
    L"360drv.exe", L"diskmgmt.msc", L"rstrui.exe",
};
static const wchar_t* const kSeed6_NAME[] = {
    L"任务管理器", L"命令提示符", L"cmd", L"powershell", L"控制面板", L"注册表", L"压缩", L"解压", L"winrar",
    L"7-zip", L"7z", L"bandizip", L"驱动", L"驱动精灵", L"驱动总裁", L"驱动人生", L"鲁大师", L"优化", L"清理",
    L"everything", L"ultraiso", L"远程", L"远程控制", L"todesk", L"向日葵", L"teamviewer",
    L"gameviewer", L"磁盘", L"分区", L"系统工具", L"截图", L"画图", L"uu远程", L"uu加速", L"远程协助", L"snipaste",
    L"everything",
};
static const wchar_t* const kSeed6_PROD[] = {
    L"winrar", L"7-zip", L"bandizip", L"everything", L"系统", L"system", L"driver", L"驱动", L"磁盘",
    L"远程控制", L"remote desktop", L"gameviewer",
};

static const wchar_t* const kSeed7_EXE[] = {
    L"photoshop.exe", L"illustrator.exe", L"premiere.exe", L"afterfx.exe", L"paint.net.exe",
    L"gimp.exe", L"inkscape.exe", L"coreldraw.exe", L"c4d.exe", L"blender.exe", L"keyshot.exe",
    L"figma.exe", L"axure.exe", L"xmind.exe", L"ps.exe", L"krita.exe", L"sketchup.exe",
    L"autocad.exe", L"3dsmax.exe", L"shotcut.exe", L"davinciresolve.exe", L"vegaspro.exe",
    L"unity.exe", L"unreal.exe", L"photoshop2023.exe", L"photoshop2024.exe",
    L"illustrator2023.exe", L"crealityprint.exe", L"cura.exe", L"orcaslicer.exe",
};
static const wchar_t* const kSeed7_NAME[] = {
    L"photoshop", L"illustrator", L"premiere", L"after effect", L"aftereffects", L"设计", L"绘画",
    L"gimp", L"inkscape", L"blender", L"c4d", L"三维", L"3d打印", L"figma", L"xmind", L"思维导图",
    L"cad", L"剪映", L"达芬奇", L"视频剪辑", L"美图", L"creality", L"切片", L"slicer", L"paint.net",
    L"krita", L"sketchup", L"autocad", L"3ds max", L"coreldraw",
};
static const wchar_t* const kSeed7_PROD[] = {
    L"photoshop", L"illustrator", L"premiere", L"after effects", L"adobe", L"design", L"设计",
    L"blender", L"creality", L"paint", L"slicer",
};

static const wchar_t* const kSeed8_EXE[] = {
    L"thunder.exe", L"xunlei.exe", L"qbittorrent.exe", L"utorrent.exe", L"transmission.exe",
    L"idman.exe", L"aria2c.exe", L"quark.exe", L"adrive.exe", L"aliyundrive.exe",
    L"baidunetdisk.exe", L"onedrive.exe", L"115br.exe", L"pikpak.exe", L"motrix.exe",
    L"fdm.exe", L"eagleget.exe", L"迅雷.exe", L"夸克网盘.exe",
};
static const wchar_t* const kSeed8_NAME[] = {
    L"迅雷", L"thunder", L"xunlei", L"bt下载", L"比特彗星", L"bitcomet", L"qbittorrent", L"qbit",
    L"utorrent", L"下载", L"网盘", L"夸克", L"quark", L"阿里云盘", L"aliyun", L"百度网盘", L"baidu netdisk",
    L"onedrive", L"115", L"pikpak", L"motrix", L"idm", L"下载工具", L"百度云",
};
static const wchar_t* const kSeed8_PROD[] = {
    L"thunder", L"xunlei", L"download", L"bitcomet", L"utorrent", L"qbittorrent", L"下载",
    L"netdisk", L"网盘",
};

static const wchar_t* const kSeed9_EXE[] = {
    L"v2rayn.exe", L"clash.exe", L"clashforwindows.exe", L"clash-verge.exe", L"clashverge.exe",
    L"flclash.exe", L"karing.exe", L"nekoray.exe", L"sing-box.exe", L"mihomo.exe",
    L"v2ray.exe", L"xray.exe", L"kudu.exe", L"gateway.exe", L"frp.exe", L"ssh.exe",
    L"filezilla.exe", L"winbox.exe",
};
static const wchar_t* const kSeed9_NAME[] = {
    L"v2ray", L"clash", L"flclash", L"代理", L"加速器", L"梯子", L"vpn", L"network", L"网络工具",
    L"sing-box", L"mihomo", L"nekoray", L"karing", L"xray", L"gateway", L"frp", L"内网穿透",
    L"网络诊断", L"ping", L"抓包",
};
static const wchar_t* const kSeed9_PROD[] = {
    L"v2ray", L"clash", L"sing-box", L"mihomo", L"vpn", L"proxy", L"network", L"网络",
    L"gateway",
};

static const wchar_t* const kSeed10_EXE[] = {
    L"notepad.exe", L"typora.exe",
};
static const wchar_t* const kSeed10_NAME[] = {
    L"obsidian", L"印象笔记", L"evernote", L"notion", L"为知笔记", L"语雀", L"文档", L"资料", L"说明",
    L"readme", L"手册", L"指南", L"教程", L"报告", L"简历", L"笔记",
};
static const wchar_t* const kSeed10_PROD[] = {
    L"obsidian", L"evernote", L"notion", L"typora", L"笔记", L"note",
};

static const wchar_t* const kSeed11_EXE[] = { L"" };
static const wchar_t* const kSeed11_NAME[] = { L"" };
static const wchar_t* const kSeed11_PROD[] = { L"" };

static const wchar_t* const kSeed12_EXE[] = { L"" };
static const wchar_t* const kSeed12_NAME[] = { L"" };
static const wchar_t* const kSeed12_PROD[] = { L"" };

inline const RuleCatData kSeedCats[] = {
    { L"browser", L"浏览器", L"Browser", L"🌐", kSeed0_EXE, 13, kSeed0_NAME, 12, kSeed0_PROD, 5,
      nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0 },
    { L"chat", L"社交通讯", L"Chat", L"💬", kSeed1_EXE, 12, kSeed1_NAME, 16, kSeed1_PROD, 10,
      nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0 },
    { L"media", L"影音媒体", L"Media", L"🎬", kSeed2_EXE, 22, kSeed2_NAME, 26, kSeed2_PROD, 8,
      nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0 },
    { L"game", L"游戏", L"Games", L"🎮", kSeed3_EXE, 15, kSeed3_NAME, 20, kSeed3_PROD, 6,
      nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0 },
    { L"office", L"办公软件", L"Office", L"📊", kSeed4_EXE, 14, kSeed4_NAME, 20, kSeed4_PROD, 10,
      nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0 },
    { L"dev", L"开发工具", L"Dev Tools", L"🔧", kSeed5_EXE, 46, kSeed5_NAME, 44, kSeed5_PROD, 14,
      nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0 },
    { L"sys", L"系统工具", L"System", L"⚙️", kSeed6_EXE, 33, kSeed6_NAME, 37, kSeed6_PROD, 12,
      nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0 },
    { L"design", L"图像设计", L"Design", L"🎨", kSeed7_EXE, 30, kSeed7_NAME, 30, kSeed7_PROD, 11,
      nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0 },
    { L"download", L"下载工具", L"Download", L"⬇️", kSeed8_EXE, 19, kSeed8_NAME, 24, kSeed8_PROD, 9,
      nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0 },
    { L"network", L"网络工具", L"Network", L"🌍", kSeed9_EXE, 18, kSeed9_NAME, 20, kSeed9_PROD, 9,
      nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0 },
    { L"docs", L"文档资料", L"Docs", L"📄", kSeed10_EXE, 2, kSeed10_NAME, 16, kSeed10_PROD, 6,
      nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0 },
    { L"folder", L"文件夹", L"Folders", L"📁", kSeed11_EXE, 0, kSeed11_NAME, 0, kSeed11_PROD, 0,
      nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0 },

    { L"sysicon", L"系统图标", L"System Icons", L"🖥️", nullptr, 0, nullptr, 0, nullptr, 0,
      nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0 },
    { L"other", L"其他", L"Other", L"📦", kSeed12_EXE, 0, kSeed12_NAME, 0, kSeed12_PROD, 0,
      nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0 },
};
inline const int kSeedCatsCount = 14;
