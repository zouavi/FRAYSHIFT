// Answers of the typed commands, see RixeCommandTexts.h.
#include "RixeCommandTexts.h"

namespace RixeCommandTexts
{
namespace
{
	// Key, English, French, Simplified Chinese, Japanese: the order of RixeReportTexts::ELang. The Chinese and Japanese
	// texts still need a native review. Tools/localization_consistency.py and Tools/test_command_texts.py read this table.
	const TCHAR* const CommandTexts[][5] =
	{
		// Invitation: the address typed by the host.
		{ TEXT("Invite.BadAddress"), TEXT("Invalid address. Example: 203.0.113.5 or 203.0.113.5:7777."), TEXT("Adresse invalide : attendu par exemple 203.0.113.5 ou 203.0.113.5:7777."), TEXT("地址无效。示例：203.0.113.5 或 203.0.113.5:7777。"), TEXT("無効なアドレスです。例：203.0.113.5 または 203.0.113.5:7777。") },
		// /join
		{ TEXT("Join.Usage"), TEXT("Usage: /join CODE"), TEXT("Usage : /join CODE"), TEXT("用法：/join CODE"), TEXT("使用方法：/join CODE") },
		// /block
		{ TEXT("Block.Usage"), TEXT("Usage: /block name"), TEXT("Usage : /block nom"), TEXT("用法：/block 名称"), TEXT("使用方法：/block name") },
		// /profil
		{ TEXT("Profile.NoPseudonym"), TEXT("No display name chosen. Usage: /profil pseudo NAME"), TEXT("Aucun pseudonyme choisi. Usage : /profil pseudo NOM"), TEXT("尚未选择昵称。用法：/profil pseudo 名称"), TEXT("表示名が設定されていません。使用方法：/profil pseudo NAME") },
		{ TEXT("Profile.Pseudonym"), TEXT("Your display name: {0}"), TEXT("Votre pseudonyme : {0}"), TEXT("您的昵称：{0}"), TEXT("あなたの表示名：{0}") },
		{ TEXT("Profile.AddUsage"), TEXT("Usage: /profil ajouter NAME~CODE"), TEXT("Usage : /profil ajouter NOM~CODE"), TEXT("用法：/profil ajouter 名称~CODE"), TEXT("使用方法：/profil ajouter NAME~CODE") },
		{ TEXT("Profile.FriendRemoved"), TEXT("Friend removed."), TEXT("Ami retiré."), TEXT("已移除好友。"), TEXT("フレンドを削除しました。") },
		{ TEXT("Profile.RemoveUsage"), TEXT("Usage: /profil retirer NAME (friend not found or name missing)."), TEXT("Usage : /profil retirer NOM (ami introuvable ou nom manquant)."), TEXT("用法：/profil retirer 名称（未找到好友或缺少名称）。"), TEXT("使用方法：/profil retirer NAME（フレンドが見つからないか、名前がありません）。") },
		{ TEXT("Profile.ImportUsage"), TEXT("Usage: /profil importer CODE (replaces your ID and your friends)."), TEXT("Usage : /profil importer CODE (remplace votre identifiant et vos amis)."), TEXT("用法：/profil importer CODE（将替换您的标识符和好友）。"), TEXT("使用方法：/profil importer CODE（あなたの識別子とフレンドを置き換えます）。") },
		{ TEXT("Profile.Progress"), TEXT("Progress: "), TEXT("Progression : "), TEXT("进度："), TEXT("進行状況：") },
		{ TEXT("Profile.EncryptedExportUsage"), TEXT("Usage: /profil exporter-chiffre PASSWORD (at least {0} characters, no spaces)."), TEXT("Usage : /profil exporter-chiffre MOTDEPASSE (au moins {0} caractères, sans espace)."), TEXT("用法：/profil exporter-chiffre 密码（至少 {0} 个字符，不能含空格）。"), TEXT("使用方法：/profil exporter-chiffre PASSWORD（空白を含まない{0}文字以上）。") },
		{ TEXT("Profile.EncryptedImportUsage"), TEXT("Usage: /profil importer-chiffre PASSWORD CODE (replaces your ID and your friends)."), TEXT("Usage : /profil importer-chiffre MOTDEPASSE CODE (remplace votre identifiant et vos amis)."), TEXT("用法：/profil importer-chiffre 密码 CODE（将替换您的标识符和好友）。"), TEXT("使用方法：/profil importer-chiffre PASSWORD CODE（あなたの識別子とフレンドを置き換えます）。") },
		{ TEXT("Profile.NoFolder"), TEXT("No backup folder. Usage: /profil dossier PATH (or /profil dossier aucun)."), TEXT("Aucun dossier de sauvegarde. Usage : /profil dossier CHEMIN (ou /profil dossier aucun)."), TEXT("没有备份目录。用法：/profil dossier 路径（或 /profil dossier aucun）。"), TEXT("バックアップフォルダーがありません。使用方法：/profil dossier PATH（または /profil dossier aucun）。") },
		{ TEXT("Profile.Folder"), TEXT("Backup folder: {0}"), TEXT("Dossier de sauvegarde : {0}"), TEXT("备份目录：{0}"), TEXT("バックアップフォルダー：{0}") },
		{ TEXT("Profile.RestoreUsage"), TEXT("Usage: /profil restaurer PASSWORD [FILE] (no file: the most recent one in the folder; replaces ID, friends and progress)."), TEXT("Usage : /profil restaurer MOTDEPASSE [FICHIER] (sans fichier : la plus récente du dossier ; remplace identifiant, amis et progression)."), TEXT("用法：/profil restaurer 密码 [文件]（不指定文件：使用目录中最新的备份；将替换标识符、好友和进度）。"), TEXT("使用方法：/profil restaurer PASSWORD [FILE]（ファイル指定なし：フォルダー内の最新のバックアップ。識別子、フレンド、進行状況を置き換えます）。") },
		{ TEXT("Profile.EraseWarning"), TEXT("Erases all your game data on this PC: ID, friends, progress, blocked players, settings, crosshair, logs and crash reports (not the backups in your external folder or codes copied elsewhere). Type /profil effacer confirmer to confirm."), TEXT("Efface sur ce PC toutes vos données de jeu : identifiant, amis, progression, joueurs bloqués, réglages, viseur, journaux et rapports de plantage (pas les sauvegardes de votre dossier externe ni les codes copiés ailleurs). Tapez /profil effacer confirmer pour valider."), TEXT("将清除此电脑上您的所有游戏数据：标识符、好友、进度、已屏蔽的玩家、设置、准星、日志和崩溃报告（不包括外部目录中的备份以及复制到别处的代码）。输入 /profil effacer confirmer 以确认。"), TEXT("このPC上のあなたのゲームデータをすべて削除します：識別子、フレンド、進行状況、ブロックしたプレイヤー、設定、クロスヘア、ログ、クラッシュレポート（外部フォルダーのバックアップと、他の場所にコピーしたコードは削除されません）。実行するには /profil effacer confirmer と入力してください。") },
		{ TEXT("Profile.Help"), TEXT("/profil menu | pseudo NAME | code | ajouter NAME~CODE | retirer NAME | liste | stats | exporter | importer CODE | exporter-chiffre PASSWORD | importer-chiffre PASSWORD CODE | dossier PATH | sauvegarder PASSWORD | restaurer PASSWORD [FILE] | effacer confirmer"), TEXT("/profil menu | pseudo NOM | code | ajouter NOM~CODE | retirer NOM | liste | stats | exporter | importer CODE | exporter-chiffre MOTDEPASSE | importer-chiffre MOTDEPASSE CODE | dossier CHEMIN | sauvegarder MOTDEPASSE | restaurer MOTDEPASSE [FICHIER] | effacer confirmer"), TEXT("/profil menu | pseudo 名称 | code | ajouter 名称~CODE | retirer 名称 | liste | stats | exporter | importer CODE | exporter-chiffre 密码 | importer-chiffre 密码 CODE | dossier 路径 | sauvegarder 密码 | restaurer 密码 [文件] | effacer confirmer"), TEXT("/profil menu | pseudo NAME | code | ajouter NAME~CODE | retirer NAME | liste | stats | exporter | importer CODE | exporter-chiffre PASSWORD | importer-chiffre PASSWORD CODE | dossier PATH | sauvegarder PASSWORD | restaurer PASSWORD [FILE] | effacer confirmer") },
	};
}

const TCHAR* Get(const TCHAR* Key, RixeReportTexts::ELang Language)
{
	const int32 Column = Language < RixeReportTexts::ELang::Count ? 1 + static_cast<int32>(Language) : 1;
	for (const auto& Row : CommandTexts)
	{
		if (FCString::Strcmp(Row[0], Key) == 0)
		{
			return Row[Column];
		}
	}
	return Key;
}

const TCHAR* Get(const TCHAR* Key)
{
	return RixeCommandTexts::Get(Key, RixeReportTexts::Current());
}
}
