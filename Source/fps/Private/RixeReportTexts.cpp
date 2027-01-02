// Texts of the bug report and of the statistics export, see RixeReportTexts.h.
#include "RixeReportTexts.h"

#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"

namespace RixeReportTexts
{
namespace
{
	// Key, English, French, Simplified Chinese, Japanese: the order of ELang. The Chinese and Japanese texts still need
	// a native review. Tools/localization_consistency.py and Tools/test_report_texts.py read this table.
	const TCHAR* const Texts[][5] =
	{
		// Bug report: placeholders of what was removed.
		{ TEXT("Bug.Removed"), TEXT("[removed]"), TEXT("[retiré]"), TEXT("[已移除]"), TEXT("[削除済み]") },
		{ TEXT("Bug.Name"), TEXT("[name]"), TEXT("[nom]"), TEXT("[名称]"), TEXT("[名前]") },
		// Bug report: what the player wrote.
		{ TEXT("Bug.Title"), TEXT("FRAYSHIFT - bug report {0}"), TEXT("FRAYSHIFT - signalement de bug {0}"), TEXT("FRAYSHIFT - 错误报告 {0}"), TEXT("FRAYSHIFT - バグ報告 {0}") },
		{ TEXT("Bug.Notice"), TEXT("Written on this PC. The game sends nothing."), TEXT("Écrit sur ce PC. Le jeu n'envoie rien."), TEXT("已写入此电脑。游戏不会发送任何内容。"), TEXT("この PC に保存されました。ゲームは何も送信しません。") },
		{ TEXT("Bug.Category"), TEXT("Category: {0}"), TEXT("Catégorie : {0}"), TEXT("类别：{0}"), TEXT("カテゴリ：{0}") },
		{ TEXT("Bug.Category.Crash"), TEXT("Crash"), TEXT("Crash"), TEXT("崩溃"), TEXT("クラッシュ") },
		{ TEXT("Bug.Category.Visual"), TEXT("Visual"), TEXT("Visuel"), TEXT("画面"), TEXT("ビジュアル") },
		{ TEXT("Bug.Category.Audio"), TEXT("Audio"), TEXT("Audio"), TEXT("音频"), TEXT("オーディオ") },
		{ TEXT("Bug.Category.Controls"), TEXT("Controls"), TEXT("Commandes"), TEXT("操作"), TEXT("操作設定") },
		{ TEXT("Bug.Category.Network"), TEXT("Network"), TEXT("Réseau"), TEXT("网络"), TEXT("ネットワーク") },
		{ TEXT("Bug.Category.Interface"), TEXT("UI"), TEXT("Interface"), TEXT("界面"), TEXT("UI") },
		{ TEXT("Bug.Category.Gameplay"), TEXT("Gameplay"), TEXT("Gameplay"), TEXT("玩法"), TEXT("ゲームプレイ") },
		{ TEXT("Bug.Description"), TEXT("Description:"), TEXT("Description :"), TEXT("描述："), TEXT("説明：") },
		{ TEXT("Bug.Steps"), TEXT("Steps to reproduce:"), TEXT("Étapes pour reproduire :"), TEXT("复现步骤："), TEXT("再現手順：") },
		{ TEXT("Bug.Expected"), TEXT("Expected result:"), TEXT("Résultat attendu :"), TEXT("预期结果："), TEXT("期待される結果：") },
		{ TEXT("Bug.Observed"), TEXT("Observed result:"), TEXT("Résultat observé :"), TEXT("实际结果："), TEXT("実際の結果：") },
		{ TEXT("Bug.Complement"), TEXT("Addition"), TEXT("Complément"), TEXT("补充"), TEXT("追記") },
		// Bug report: context, only when the player allows it.
		{ TEXT("Bug.Context"), TEXT("Context (allowed)"), TEXT("Contexte (autorisé)"), TEXT("上下文（已允许）"), TEXT("コンテキスト（許可済み）") },
		{ TEXT("Bug.GameVersion"), TEXT("Game version: {0}"), TEXT("Version du jeu : {0}"), TEXT("游戏版本：{0}"), TEXT("ゲームバージョン：{0}") },
		{ TEXT("Bug.UnknownVersion"), TEXT("unknown"), TEXT("inconnue"), TEXT("未知"), TEXT("不明") },
		{ TEXT("Bug.Build"), TEXT("Build: {0} ({1})"), TEXT("Build : {0} ({1})"), TEXT("构建：{0} ({1})"), TEXT("ビルド：{0} ({1})") },
		{ TEXT("Bug.Platform"), TEXT("Platform: {0}"), TEXT("Plateforme : {0}"), TEXT("平台：{0}"), TEXT("プラットフォーム：{0}") },
		{ TEXT("Bug.Map"), TEXT("Map: {0}"), TEXT("Carte : {0}"), TEXT("地图：{0}"), TEXT("マップ：{0}") },
		{ TEXT("Bug.NoMap"), TEXT("none"), TEXT("aucune"), TEXT("无"), TEXT("なし") },
		// Bug report: technical report, only when the player allows it.
		{ TEXT("Bug.Technical"), TEXT("Technical report (allowed)"), TEXT("Rapport technique (autorisé)"), TEXT("技术报告（已允许）"), TEXT("技術レポート（許可済み）") },
		{ TEXT("Bug.System"), TEXT("System: {0}"), TEXT("Système : {0}"), TEXT("系统：{0}"), TEXT("システム：{0}") },
		{ TEXT("Bug.Processor"), TEXT("Processor: {0}"), TEXT("Processeur : {0}"), TEXT("处理器：{0}"), TEXT("プロセッサー：{0}") },
		{ TEXT("Bug.Graphics"), TEXT("Graphics card: {0}"), TEXT("Carte graphique : {0}"), TEXT("显卡：{0}"), TEXT("グラフィックカード：{0}") },
		{ TEXT("Bug.Memory"), TEXT("Memory: {0} GB"), TEXT("Mémoire : {0} Go"), TEXT("内存：{0} GB"), TEXT("メモリ：{0} GB") },
		{ TEXT("Bug.Renderer"), TEXT("Renderer: {0}"), TEXT("Rendu : {0}"), TEXT("渲染：{0}"), TEXT("レンダラー：{0}") },
		{ TEXT("Bug.NoRenderer"), TEXT("none"), TEXT("aucun"), TEXT("无"), TEXT("なし") },
		{ TEXT("Bug.Connection"), TEXT("Connection: {0}, {1} player(s){2}"), TEXT("Connexion : {0}, {1} joueur(s){2}"), TEXT("连接：{0}，{1} 名玩家{2}"), TEXT("接続：{0}、プレイヤー {1} 人{2}") },
		{ TEXT("Bug.Ping"), TEXT(", ping {0} ms"), TEXT(", ping {0} ms"), TEXT("，延迟 {0} ms"), TEXT("、ping {0} ms") },
		{ TEXT("Bug.NoMatch"), TEXT("no match"), TEXT("aucune partie"), TEXT("无对局"), TEXT("マッチなし") },
		{ TEXT("Bug.Client"), TEXT("client of another player"), TEXT("client d'un autre joueur"), TEXT("已加入其他玩家的主机"), TEXT("他のプレイヤーのホストに参加中") },
		{ TEXT("Bug.Host"), TEXT("host"), TEXT("hôte"), TEXT("房主"), TEXT("ホスト") },
		{ TEXT("Bug.Dedicated"), TEXT("dedicated server"), TEXT("serveur dédié"), TEXT("专用服务器"), TEXT("専用サーバー") },
		{ TEXT("Bug.Solo"), TEXT("solo"), TEXT("solo"), TEXT("单人"), TEXT("ソロ") },
		{ TEXT("Bug.CurrentLog"), TEXT("Errors in the current log:"), TEXT("Erreurs du journal en cours :"), TEXT("当前日志中的错误："), TEXT("現在のログのエラー：") },
		{ TEXT("Bug.PreviousLog"), TEXT("Errors in the previous log:"), TEXT("Erreurs du journal précédent :"), TEXT("上一份日志中的错误："), TEXT("前回のログのエラー：") },
		{ TEXT("Bug.Crashes"), TEXT("Crash reports on this PC: {0}"), TEXT("Rapports de crash sur ce PC : {0}"), TEXT("此电脑上的崩溃报告：{0}"), TEXT("この PC のクラッシュレポート：{0}") },
		// Statistics export: what the files do not hold.
		{ TEXT("Stat.LimitLocal"), TEXT("Statistics kept on this PC, not verified by a central service."), TEXT("Statistiques gardées sur ce PC, non vérifiées par un service central."), TEXT("统计数据保存在此电脑上，未经中央服务验证。"), TEXT("戦績はこの PC に保存されたもので、中央サービスによる検証は受けていません。") },
		{ TEXT("Stat.LimitSince"), TEXT("Totals since recording began on this PC; older matches are not counted."), TEXT("Totaux depuis le début de l'enregistrement sur ce PC ; les parties plus anciennes ne sont pas comptées."), TEXT("总计自此电脑开始记录时算起；更早的对局不计入。"), TEXT("合計はこの PC で記録を始めてからのものです。それ以前のマッチは含まれません。") },
		{ TEXT("Stat.LimitHistory"), TEXT("Details per match and per map come from the match history: the last 500 finished matches at most, nothing from before it was created or while it is turned off."), TEXT("Le détail par partie et par carte vient de l'historique : 500 dernières parties terminées au plus, rien avant sa création ni pendant qu'il est désactivé."), TEXT("每场对局和每张地图的明细来自对局记录：最多为最近 500 场已结束的对局，不包含记录创建之前或关闭期间的对局。"), TEXT("マッチ別とマップ別の詳細はマッチ履歴によるものです。終了したマッチの直近 500 件までで、履歴の作成前や無効にしている間のものは含まれません。") },
		{ TEXT("Stat.LimitPeriod"), TEXT("The chosen period only applies to the matches of the history; the other statistics are totals."), TEXT("La période choisie ne concerne que les parties de l'historique ; les autres statistiques sont des totaux."), TEXT("所选时间段仅适用于对局记录中的对局；其他统计数据均为总计。"), TEXT("選択した期間はマッチ履歴のマッチにのみ適用されます。その他の戦績は合計です。") },
		{ TEXT("Stat.LimitWeapons"), TEXT("No details per weapon are recorded, so they cannot be exported."), TEXT("Aucun détail par arme n'est enregistré ; il ne peut donc pas être exporté."), TEXT("游戏不记录每种武器的明细，因此无法导出。"), TEXT("武器別の詳細は記録されないため、エクスポートできません。") },
		{ TEXT("Stat.LimitEmpty"), TEXT("An empty value (null in JSON) was never recorded or cannot be calculated: it is not a zero."), TEXT("Une valeur vide (null en JSON) n'a jamais été enregistrée ou ne peut pas être calculée : ce n'est pas un zéro."), TEXT("空值（JSON 中为 null）表示从未记录或无法计算，并不是零。"), TEXT("空の値（JSON では null）は、一度も記録されていないか計算できないことを示します。ゼロではありません。") },
		// Statistics export: definitions of the fields. The two formulas are made of field names.
		{ TEXT("Stat.Matches"), TEXT("Matches finished while the player was in them."), TEXT("Parties terminées pendant que le joueur y était."), TEXT("玩家在场时结束的对局。"), TEXT("プレイヤーの参加中に終了したマッチ。") },
		{ TEXT("Stat.Wins"), TEXT("Matches won."), TEXT("Parties gagnées."), TEXT("获胜的对局。"), TEXT("勝利したマッチ。") },
		{ TEXT("Stat.Losses"), TEXT("Matches lost."), TEXT("Parties perdues."), TEXT("失败的对局。"), TEXT("敗北したマッチ。") },
		{ TEXT("Stat.Draws"), TEXT("Matches drawn."), TEXT("Parties nulles."), TEXT("平局的对局。"), TEXT("引き分けのマッチ。") },
		{ TEXT("Stat.Kills"), TEXT("Kills credited to the player by the match host."), TEXT("Éliminations attribuées au joueur par l'hôte de la partie."), TEXT("由对局房主计入该玩家的击杀。"), TEXT("マッチのホストがプレイヤーに記録したキル。") },
		{ TEXT("Stat.Deaths"), TEXT("Deaths of the player."), TEXT("Morts du joueur."), TEXT("玩家的死亡次数。"), TEXT("プレイヤーのデス。") },
		{ TEXT("Stat.WinRate"), TEXT("wins / matches_played x 100."), TEXT("wins / matches_played x 100."), TEXT("wins / matches_played x 100."), TEXT("wins / matches_played x 100.") },
		{ TEXT("Stat.KillsPerDeath"), TEXT("kills / deaths."), TEXT("kills / deaths."), TEXT("kills / deaths."), TEXT("kills / deaths.") },
		{ TEXT("Stat.Domination"), TEXT("Domination"), TEXT("Domination"), TEXT("据点争夺"), TEXT("ドミネーション") },
		{ TEXT("Stat.Assists"), TEXT("Assists credited to the player by the match host."), TEXT("Assistances attribuées au joueur par l'hôte de la partie."), TEXT("由对局房主计入该玩家的助攻。"), TEXT("マッチのホストがプレイヤーに記録したアシスト。") },
		{ TEXT("Stat.Contribution"), TEXT("Contribution of the finished matches: 100 per kill, 60 per assist, 150 per win."), TEXT("Contribution des parties terminées : 100 par élimination, 60 par assistance, 150 par victoire."), TEXT("已结束对局的贡献：每次击杀 100，每次助攻 60，每场胜利 150。"), TEXT("終了したマッチの貢献度：キルごとに 100、アシストごとに 60、勝利ごとに 150。") },
		{ TEXT("Stat.Xp"), TEXT("Total experience."), TEXT("Expérience totale."), TEXT("总经验值。"), TEXT("合計 XP。") },
		{ TEXT("Stat.Level"), TEXT("Level: 1 at the start, one more every 1000 XP."), TEXT("Niveau : 1 au départ, un de plus tous les 1000 XP."), TEXT("等级：初始为 1，每 1000 XP 提升一级。"), TEXT("レベル：開始時は 1、1000 XP ごとに 1 上がります。") },
		// Statistics export: the file itself.
		{ TEXT("Stat.Format"), TEXT("Version of the format of this file."), TEXT("Version du format de ce fichier."), TEXT("此文件格式的版本。"), TEXT("このファイルの形式のバージョン。") },
		{ TEXT("Stat.GameVersion"), TEXT("Version of the game that wrote this file."), TEXT("Version du jeu qui a écrit ce fichier."), TEXT("写入此文件的游戏版本。"), TEXT("このファイルを書き出したゲームのバージョン。") },
		{ TEXT("Stat.ExportedAt"), TEXT("Date of the export, universal time (UTC)."), TEXT("Date de l'export, heure universelle (UTC)."), TEXT("导出日期，协调世界时 (UTC)。"), TEXT("エクスポート日時、協定世界時 (UTC)。") },
		{ TEXT("Stat.Period"), TEXT("Period of the matches of the history, in days; 0 = all."), TEXT("Période des parties de l'historique, en jours ; 0 = toutes."), TEXT("对局记录中对局的时间段，以天为单位；0 = 全部。"), TEXT("マッチ履歴の対象期間（日数）。0 = すべて。") },
		{ TEXT("Stat.HistoryMatches"), TEXT("Matches of the history in this export."), TEXT("Parties de l'historique dans cet export."), TEXT("此次导出包含的对局记录中的对局。"), TEXT("このエクスポートに含まれるマッチ履歴のマッチ。") },
	};
}

ELang Current()
{
	const FString Name = FInternationalization::Get().GetCurrentLanguage()->GetName();
	return Name.StartsWith(TEXT("fr")) ? ELang::Fr : Name.StartsWith(TEXT("zh")) ? ELang::ZhHans : Name.StartsWith(TEXT("ja")) ? ELang::Ja : ELang::En;
}

const TCHAR* Get(const TCHAR* Key, ELang Language)
{
	const int32 Column = Language < ELang::Count ? 1 + static_cast<int32>(Language) : 1;
	for (const auto& Row : Texts)
	{
		if (FCString::Strcmp(Row[0], Key) == 0)
		{
			return Row[Column];
		}
	}
	return Key;
}
}
