/* 版权所有 (C) 2019 Nunuhara Cabbage <nunuhara@haniwa.technology>
 *
 * 本程序是自由软件：你可以依据自由软件基金会发布的 GNU 通用公共许可证
 * （第 2 版，或你选择的任何更高版本）的条款，重新分发和/或修改本程序。
 *
 * 分发本程序是希望它有用，但不作任何担保，甚至不担保适销性或
 * 适用于特定用途。详见 GNU 通用公共许可证。
 *
 * 你应当已经随本程序收到一份 GNU 通用公共许可证的副本；
 * 如果没有，见 <http://gnu.org/licenses/>。
 */

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <dirent.h>
#include <limits.h>
#include <assert.h>

#include "system4.h"
#include "system4/ald.h"
#include "system4/afa.h"
#include "system4/cg.h"
#include "system4/file.h"
#include "system4/hashtable.h"
#include "system4/string.h"
#include "system4/utfsjis.h"

#include "xsystem4.h"
#include "asset_manager.h"
#include "gfx/font.h"

enum archive_type {
	AR_TYPE_ALD,
	AR_TYPE_AFA,
	AR_TYPE_MAX
};

const char *asset_strtype(enum asset_type type)
{
	switch (type) {
	case ASSET_BGM:   return "BGM";
	case ASSET_SOUND: return "Sound";
	case ASSET_VOICE: return "Voice";
	case ASSET_CG:    return "CG";
	case ASSET_FLAT:  return "Flat";
	case ASSET_PACT:  return "Pact";
	case ASSET_DATA:  return "Data";
	case ASSET_FLASH: return "Flash";
	}
	return "Invalid";
}

#define MAX_ARCHIVES 64  /* Rance10 LoadAdditionalAFAFile registers >8 archives (D70) */

struct asset_manager {
	bool (*load_archive)(struct asset_manager *manager, const char *name);
	bool (*exists_by_id)(struct asset_manager *manager, int id);
	bool (*exists_by_name)(struct asset_manager *manager, const char *name, int *id_out);
	struct archive_data *(*get_by_id)(struct asset_manager *manager, int id);
	struct archive_data *(*get_by_name)(struct asset_manager *manager, const char *name, int *id_out);
	/* [D498] 精确匹配（只有 AFA 管理器实现；ALD 无名字表，保持 NULL）。 */
	bool (*exists_by_name_exact)(struct asset_manager *manager, const char *name, int *id_out);
	struct archive_data *(*get_by_name_exact)(struct asset_manager *manager, const char *name, int *id_out);
};

// XXX：《大帝国》《Shaman's Sanctuary》的 AFAv1 也走这里
struct asset_manager_ald {
	struct asset_manager manager;
	struct archive *archive;
};

struct asset_manager_afa {
	struct asset_manager manager;
	struct afa_archive *archives[MAX_ARCHIVES];
};

static struct asset_manager *assets[ASSET_TYPE_MAX] = {0};

bool asset_manager_load_archive(enum asset_type type, const char *archive_name)
{
	if (!assets[type])
		return false;
	if (!assets[type]->load_archive)
		ERROR("load_archive not supported on this archive type");
	char *path = gamedir_path(archive_name);
	bool r = assets[type]->load_archive(assets[type], path);
	free(path);
	return r;
}

bool asset_exists(enum asset_type type, int id)
{
	if (!assets[type])
		return false;
	return assets[type]->exists_by_id(assets[type], id);
}

/* [D575c] 归档名字枚举用的上下文与回调。 */
struct cg_list_ctx {
	const char *sub;
	int matched;
	int shown;
	int samples;
};

static void cg_list_cb(struct archive_data *data, void *_ctx)
{
	struct cg_list_ctx *ctx = (struct cg_list_ctx*)_ctx;
	if (!data || !data->name)
		return;
	if (ctx->samples < 3) {
		ctx->samples++;
		NOTICE("[cgsample] '%s'", data->name);
	}
	if (ctx->sub && strstr(data->name, ctx->sub)) {
		ctx->matched++;
		if (ctx->shown < 12) {
			ctx->shown++;
			NOTICE("[cglist] '%s'", data->name);
		}
	}
}

/* [D575] 一次性探针：开机后第一次查 CG 时，把候选名字逐个查一遍。
 * 用来判断「Missing CG」是名字写法/编码不匹配，还是归档里确实没有。 */
static void cg_probe_once(void);

bool asset_exists_by_name(enum asset_type type, const char *name, int *id_out)
{
	if (type == ASSET_CG)
		cg_probe_once();
	if (!assets[type])
		return false;
	if (!assets[type]->exists_by_name)
		ERROR("exists_by_name not supported on this archive type");
	return assets[type]->exists_by_name(assets[type], name, id_out);
}

struct archive_data *asset_get(enum asset_type type, int id)
{
	if (!assets[type])
		return NULL;
	return assets[type]->get_by_id(assets[type], id);
}

struct archive_data *asset_get_by_name(enum asset_type type, const char *name, int *id_out)
{
	if (!assets[type])
		return NULL;
	if (!assets[type]->get_by_name)
		ERROR("get_by_name not supported on this archive type");
	return assets[type]->get_by_name(assets[type], name, id_out);
}

/* [D498] 精确匹配包装：不支持的管理器（ALD）安静返回 false/NULL，
 * 让调用方走自己的回退，而不是 ERROR 杀进程。 */
static void cg_probe_once(void)
{
	static bool done = false;
	if (done)
		return;
	done = true;
	/* [D575b] 先把候选归档挂上，再探名字：用来排除「CG2~5 没装载」。 */
	const char *extra = getenv("XSYS4_CG_EXTRA");
	if (extra && *extra) {
		char ebuf[512];
		snprintf(ebuf, sizeof(ebuf), "%s", extra);
		char *esave = NULL;
		for (char *etok = strtok_r(ebuf, ",", &esave); etok;
		     etok = strtok_r(NULL, ",", &esave)) {
			bool eok = asset_manager_load_archive(ASSET_CG, etok);
			NOTICE("[cgextra] '%s' -> %d", etok, eok);
		}
	}
	/* [D575c] 列名字：看引擎侧真实键长什么样（编码、全角、扩展名）。 */
	const char *lsub = getenv("XSYS4_CG_LISTSUB");
	if (lsub && *lsub && assets[ASSET_CG]) {
		struct asset_manager_afa *m = (struct asset_manager_afa*)assets[ASSET_CG];
		struct cg_list_ctx ctx = { lsub, 0, 0, 0 };
		int narch = 0;
		for (int i = 0; i < MAX_ARCHIVES && m->archives[i]; i++) {
			archive_for_each(&m->archives[i]->ar, cg_list_cb, &ctx);
			narch++;
		}
		NOTICE("[cglist] sub='%s' matched=%d archives=%d", lsub, ctx.matched, narch);
	}
	const char *env = getenv("XSYS4_CG_PROBE");
	const char *path = getenv("XSYS4_CG_PROBE_FILE");
	if (path && *path) {
		FILE *fp = fopen(path, "r");
		if (fp) {
			char line[512];
			while (fgets(line, sizeof(line), fp)) {
				size_t len = strlen(line);
				while (len && (line[len-1] == '\n' || line[len-1] == '\r'))
					line[--len] = 0;
				if (!len)
					continue;
				int id = -1;
				bool ok = asset_exists_by_name(ASSET_CG, line, &id);
				NOTICE("[cgprobe] '%s' -> %d (id=%d)", line, ok, id);
			}
			fclose(fp);
			return;
		}
	}
	if (!env || !*env)
		return;
	char buf[2048];
	snprintf(buf, sizeof(buf), "%s", env);
	char *save = NULL;
	for (char *tok = strtok_r(buf, "|", &save); tok; tok = strtok_r(NULL, "|", &save)) {
		int id = -1;
		bool ok = asset_exists_by_name(ASSET_CG, tok, &id);
		NOTICE("[cgprobe] '%s' -> %d (id=%d)", tok, ok, id);
	}
}

bool asset_exists_by_name_exact(enum asset_type type, const char *name, int *id_out)
{
	if (!assets[type] || !assets[type]->exists_by_name_exact)
		return false;
	return assets[type]->exists_by_name_exact(assets[type], name, id_out);
}

struct archive_data *asset_get_by_name_exact(enum asset_type type, const char *name, int *id_out)
{
	if (!assets[type] || !assets[type]->get_by_name_exact)
		return NULL;
	return assets[type]->get_by_name_exact(assets[type], name, id_out);
}

struct cg *asset_cg_load(int id)
{
	struct archive_data *data = asset_get(ASSET_CG, id);
	if (!data)
		return NULL;
	struct cg *cg = cg_load_data(data);
	archive_free_data(data);
	return cg;
}

struct cg *asset_cg_load_by_name(const char *name, int *id_out)
{
	struct archive_data *data = asset_get_by_name(ASSET_CG, name, id_out);
	if (!data) {
		/* [D292] CG 按名装载失败是「画不出立绘」的第二条路径：
		 * AIN 侧 AlternativeImage 问过且命中（存在性为真），到这里却读不出，
		 * 或者名字根本没进过 AIN 的确认函数（直接 SetCGName）。
		 * 与 CGManager.IsExist 的 [cgmiss] 探针分开，两边都要看。 */
		if (getenv("XSYS4_CG_MISS_DBG")) {
			static int missed;
			if (missed < 200) {
				missed++;
				NOTICE("[cgload] '%s' LOAD FAILED", display_sjis0(name));
			}
		}
		return NULL;
	}
	/* [D292] 先取 size：data 归 release 后，archive_free_data 已把
	 * 结构体放回对象池，再读 data->size 是 use-after-free。 */
	size_t data_size = data->size;
	struct cg *cg = cg_load_data(data);
	archive_free_data(data);
	if (!cg && getenv("XSYS4_CG_MISS_DBG")) {
		static int bad;
		if (bad < 100) {
			bad++;
			NOTICE("[cgload] '%s' DECODE FAILED (size=%zu)", display_sjis0(name),
			       data_size);
		}
	}
	return cg;
}

bool asset_cg_get_metrics(int id, struct cg_metrics *metrics)
{
	struct archive_data *data = asset_get(ASSET_CG, id);
	if (!data)
		return false;
	bool r = cg_get_metrics_data(data, metrics);
	archive_free_data(data);
	return r;
}

bool asset_cg_get_metrics_by_name(const char *name, struct cg_metrics *metrics)
{
	struct archive_data *data = asset_get_by_name(ASSET_CG, name, NULL);
	if (!data)
		return false;
	bool r = cg_get_metrics_data(data, metrics);
	archive_free_data(data);
	return r;
}

static bool ald_exists_by_id(struct asset_manager *_manager, int id)
{
	struct asset_manager_ald *manager = (struct asset_manager_ald*)_manager;
	return archive_exists(manager->archive, id - 1);
}

static struct archive_data *ald_get_by_id(struct asset_manager *_manager, int id)
{
	struct asset_manager_ald *manager = (struct asset_manager_ald*)_manager;
	return archive_get(manager->archive, id - 1);
}

/* [D576] 归档键是原始 GBK/SJIS 字节，必须先转 UTF-8 再进名字索引，
 * 否则任何非 ASCII 名字（シス／カード／…）都查不到。 */
static struct string *conv_archive_name(const char *src, size_t len)
{
	char *u = sjis2utf(src, len);
	struct string *r = make_string(u, strlen(u));
	free(u);
	return r;
}

static bool afa_load_archive(struct asset_manager *_manager, const char *name)
{
	struct asset_manager_afa *manager = (struct asset_manager_afa*)_manager;
	if (manager->archives[MAX_ARCHIVES-1])
		ERROR("Archive limit exceeded");

	char path[PATH_MAX];
	snprintf(path, PATH_MAX, "%s.afa", name);

	int error;
	struct afa_archive *ar = afa_open_conv(path, MMAP_IF_64BIT, &error, conv_archive_name);
	if (!ar) {
		snprintf(path, PATH_MAX, "%s.AFA", name);
		ar = afa_open(path, MMAP_IF_64BIT, &error);
		if (!ar) {
			WARNING("Failed to open archive: %s", display_utf0(path));
			return false;
		}
	}

	for (int i = MAX_ARCHIVES - 1; i > 0; i--) {
		manager->archives[i] = manager->archives[i-1];
	}
	manager->archives[0] = ar;
	return true;
}

static bool afa_exists_by_id(struct asset_manager *_manager, int id)
{
	struct asset_manager_afa *manager = (struct asset_manager_afa*)_manager;
	for (int i = 0; i < MAX_ARCHIVES && manager->archives[i]; i++) {
		if (archive_exists(&manager->archives[i]->ar, id - 1))
			return true;
	}
	return false;
}

static struct archive_data *afa_get_by_id(struct asset_manager *_manager, int id)
{
	struct asset_manager_afa *manager = (struct asset_manager_afa*)_manager;
	for (int i = 0; i < MAX_ARCHIVES && manager->archives[i]; i++) {
		struct archive_data *data = archive_get(&manager->archives[i]->ar, id - 1);
		if (data)
			return data;
	}
	return NULL;
}

static struct archive_data *afa_get_by_name(struct asset_manager *_manager, const char *name,
		int *id_out)
{
	struct asset_manager_afa *manager = (struct asset_manager_afa*)_manager;

	for (unsigned i = 0; i < MAX_ARCHIVES && manager->archives[i]; i++) {
		struct archive_data *data;
		data = archive_get_by_basename(&manager->archives[i]->ar, name);
		if (data) {
			if (id_out)
				*id_out = data->no + 1;
			return data;
		}
	}
	return NULL;
}

static struct archive_data *afa_get_by_name_exact(struct asset_manager *_manager, const char *name,
		int *id_out)
{
	struct asset_manager_afa *manager = (struct asset_manager_afa*)_manager;

	for (unsigned i = 0; i < MAX_ARCHIVES && manager->archives[i]; i++) {
		struct archive_data *data = archive_get_by_name(&manager->archives[i]->ar, name);
		if (data) {
			if (id_out)
				*id_out = data->no + 1;
			return data;
		}
	}
	return NULL;
}

static bool afa_exists_by_name_exact(struct asset_manager *_manager, const char *name, int *id_out)
{
	struct asset_manager_afa *manager = (struct asset_manager_afa*)_manager;

	for (unsigned i = 0; i < MAX_ARCHIVES && manager->archives[i]; i++) {
		if (archive_exists_by_name(&manager->archives[i]->ar, name, id_out)) {
			if (id_out)
				*id_out += 1;
			return true;
		}
	}
	return false;
}

static bool afa_exists_by_name(struct asset_manager *_manager, const char *name, int *id_out)
{
	struct asset_manager_afa *manager = (struct asset_manager_afa*)_manager;

	for (unsigned i = 0; i < MAX_ARCHIVES && manager->archives[i]; i++) {
		if (archive_exists_by_basename(&manager->archives[i]->ar, name, id_out)) {
			if (id_out)
				*id_out += 1;
			return true;
		}
	}
	return false;
}

static void _ald_init(enum asset_type type, struct archive *ar)
{
	struct asset_manager_ald *manager = xcalloc(1, sizeof(struct asset_manager_ald));
	manager->manager.exists_by_id = ald_exists_by_id;
	manager->manager.get_by_id = ald_get_by_id;
	manager->manager.load_archive = NULL;
	manager->manager.exists_by_name = NULL;
	manager->manager.get_by_name = NULL;
	manager->archive = ar;
	assets[type] = &manager->manager;
}

static void ald_init(enum asset_type type, char **files, int count)
{
	if (count < 1)
		return;
	if (assets[type])
		WARNING("Multiple asset archives for type %s", asset_strtype(type));

	int error;
	struct archive *ar = ald_open(files, count, MMAP_IF_64BIT, &error);
	if (!ar)
		ERROR("Failed to open ALD file: %s", archive_strerror(error));

	_ald_init(type, ar);

	for (int i = 0; i < count; i++) {
		free(files[i]);
	}
}

static void afa_init(enum asset_type type, char *file)
{
	if (!file)
		return;
	if (assets[type])
		WARNING("Multiple asset archives for type %s", asset_strtype(type));

	int error;
	struct afa_archive *ar = afa_open_conv(file, MMAP_IF_64BIT, &error, conv_archive_name);
	if (!ar)
		ERROR("Failed to open AFA file: %s", archive_strerror(error));

	struct asset_manager_afa *manager = xcalloc(1, sizeof(struct asset_manager_afa));
	manager->manager.load_archive = afa_load_archive;
	manager->manager.exists_by_id = afa_exists_by_id;
	manager->manager.get_by_id = afa_get_by_id;
	manager->manager.exists_by_name = afa_exists_by_name;
	manager->manager.get_by_name = afa_get_by_name;
	manager->manager.exists_by_name_exact = afa_exists_by_name_exact;
	manager->manager.get_by_name_exact = afa_get_by_name_exact;
	manager->archives[0] = ar;
	assets[type] = &manager->manager;

	free(file);
}

static char *get_base_name(const char *ain_filename)
{
	char *path = sjis2utf(ain_filename, 0);
	char *dot = strrchr(path, '.');
	if (dot)
		*dot = '\0';
	return path;
}

void asset_manager_init(void)
{
	char *ald_filenames[ASSET_TYPE_MAX][ALD_FILEMAX] = {0};
	int ald_count[ASSET_TYPE_MAX] = {0};
	char *afa_filenames[ASSET_TYPE_MAX] = {0};
	/* [D576b] Rance10 的 CG2~CG5 / Flat2~Flat3 不在 ini 里，也不由 AIN 逐个装载；
	 * 按文件名规律把它们一并挂到对应类型下。 */
	char *extra_cg[16] = {0};
	char *extra_flat[16] = {0};
	int nr_extra_cg = 0, nr_extra_flat = 0;

	UDIR *dir;
	char *d_name;

	if (!(dir = opendir_utf8(config.game_dir))) {
		ERROR("Failed to open directory: %s", display_utf0(config.game_dir));
	}

	char *base = get_base_name(config.ain_filename);
	size_t base_len = strlen(base);

	// 取 ALD 文件名
	while ((d_name = readdir_utf8(dir))) {
		// 压缩包文件名必须以 ain 文件名开头
		if (strncasecmp(base, d_name, base_len))
			goto loop_next;
		const char *ext = file_extension(d_name);
		if (!ext)
			goto loop_next;
		if (!strcasecmp(ext, "ald")) {
			int dno = toupper(d_name[base_len+1]) - 'A';
			if (dno < 0 || dno >= ALD_FILEMAX) {
				WARNING("Invalid ALD index: %s", display_utf0(d_name));
				goto loop_next;
			}

			switch (d_name[base_len]) {
			case 'b':
			case 'B':
				ald_filenames[ASSET_BGM][dno] = path_join(config.game_dir, d_name);
				ald_count[ASSET_BGM] = max(ald_count[ASSET_BGM], dno+1);
				break;
			case 'g':
			case 'G':
				ald_filenames[ASSET_CG][dno] = path_join(config.game_dir, d_name);
				ald_count[ASSET_CG] = max(ald_count[ASSET_CG], dno+1);
				break;
			case 'w':
			case 'W':
				ald_filenames[ASSET_SOUND][dno] = path_join(config.game_dir, d_name);
				ald_count[ASSET_SOUND] = max(ald_count[ASSET_SOUND], dno+1);
				break;
			case 'd':
			case 'D':
				ald_filenames[ASSET_DATA][dno] = path_join(config.game_dir, d_name);
				ald_count[ASSET_DATA] = max(ald_count[ASSET_DATA], dno+1);
				break;
			default:
				WARNING("Unhandled ALD file: %s", display_utf0(d_name));
				break;
			}
		} else if (!strcasecmp(ext, "bgi")) {
			if (config.bgi_path) {
				WARNING("Multiple bgi files");
				goto loop_next;
			}
			config.bgi_path = path_join(config.game_dir, d_name);
		} else if (!strcasecmp(ext, "wai")) {
			if (config.wai_path) {
				WARNING("Multiple wai files");
				goto loop_next;
			}
			config.wai_path = path_join(config.game_dir, d_name);
		} else if (!strcasecmp(ext, "ex")) {
			if (config.ex_path) {
				WARNING("Multiple ex files");
				goto loop_next;
			}
			config.ex_path = path_join(config.game_dir, d_name);
		} else if (!strcasecmp(ext, "afa")) {
			const char *type = d_name + base_len;
			if (!strcmp(type, "BA.afa")) {
				afa_filenames[ASSET_BGM] = path_join(config.game_dir, d_name);
			} else if (!strcmp(type, "WA.afa") || !strcmp(type, "Sound.afa")) {
				afa_filenames[ASSET_SOUND] = path_join(config.game_dir, d_name);
			} else if (!strcmp(type, "Voice.afa")) {
				afa_filenames[ASSET_VOICE] = path_join(config.game_dir, d_name);
			} else if (!strcmp(type, "CG.afa")) {
				afa_filenames[ASSET_CG] = path_join(config.game_dir, d_name);
			} else if (!strcmp(type, "Flat.afa")) {
				afa_filenames[ASSET_FLAT] = path_join(config.game_dir, d_name);
			} else if (!strcmp(type, "Pact.afa")) {
				afa_filenames[ASSET_PACT] = path_join(config.game_dir, d_name);
			} else if (!strcmp(type, "AFF.afa")) {
				afa_filenames[ASSET_FLASH] = path_join(config.game_dir, d_name);
			} else if (!strncmp(type, "CG", 2) && type[2] >= '0' && type[2] <= '9'
			           && !strcmp(type + 3, ".afa") && nr_extra_cg < 16) {
				char *p = path_join(config.game_dir, d_name);
				p[strlen(p) - 4] = '\0';
				extra_cg[nr_extra_cg++] = p;
			} else if (!strncmp(type, "Flat", 4) && type[4] >= '0' && type[4] <= '9'
			           && !strcmp(type + 5, ".afa") && nr_extra_flat < 16) {
				char *p = path_join(config.game_dir, d_name);
				p[strlen(p) - 4] = '\0';
				extra_flat[nr_extra_flat++] = p;
			}
		} else if (!strcasecmp(ext, "fnl")) {
			if (!config.fnl_path)
				config.fnl_path = path_join(config.game_dir, d_name);
		}
	loop_next:
		free(d_name);
	}
	closedir_utf8(dir);
	free(base);

	// 打开 ALD 压缩包
	ald_init(ASSET_BGM, ald_filenames[ASSET_BGM], ald_count[ASSET_BGM]);
	ald_init(ASSET_SOUND, ald_filenames[ASSET_SOUND], ald_count[ASSET_SOUND]);
	ald_init(ASSET_VOICE, ald_filenames[ASSET_VOICE], ald_count[ASSET_VOICE]);
	ald_init(ASSET_CG, ald_filenames[ASSET_CG], ald_count[ASSET_CG]);
	ald_init(ASSET_FLAT, ald_filenames[ASSET_FLAT], ald_count[ASSET_FLAT]);
	ald_init(ASSET_PACT, ald_filenames[ASSET_PACT], ald_count[ASSET_PACT]);
	ald_init(ASSET_DATA, ald_filenames[ASSET_DATA], ald_count[ASSET_DATA]);
	ald_init(ASSET_FLASH, ald_filenames[ASSET_FLASH], ald_count[ASSET_FLASH]);

	// 打开 AFA 压缩包
	afa_init(ASSET_BGM, afa_filenames[ASSET_BGM]);
	afa_init(ASSET_SOUND, afa_filenames[ASSET_SOUND]);
	afa_init(ASSET_VOICE, afa_filenames[ASSET_VOICE]);
	afa_init(ASSET_CG, afa_filenames[ASSET_CG]);
	afa_init(ASSET_FLAT, afa_filenames[ASSET_FLAT]);
	for (int i = 0; i < nr_extra_cg; i++) {
		if (assets[ASSET_CG])
			assets[ASSET_CG]->load_archive(assets[ASSET_CG], extra_cg[i]);
		free(extra_cg[i]);
	}
	for (int i = 0; i < nr_extra_flat; i++) {
		if (assets[ASSET_FLAT])
			assets[ASSET_FLAT]->load_archive(assets[ASSET_FLAT], extra_flat[i]);
		free(extra_flat[i]);
	}
	afa_init(ASSET_PACT, afa_filenames[ASSET_PACT]);
	afa_init(ASSET_DATA, afa_filenames[ASSET_DATA]);
	afa_init(ASSET_FLASH, afa_filenames[ASSET_FLASH]);
}
