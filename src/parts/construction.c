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

#include <assert.h>
#include "system4.h"
#include "system4/cg.h"
#include "system4/string.h"
#include "system4/utfsjis.h"

#include "xsystem4.h"
#include "asset_manager.h"
#include "parts.h"
#include "parts_internal.h"


/* [D573] CG 名归一化回退：兰斯的资源名里大量出现全角 `／`、全角数字
 * （`シス／数字／幅１６／黄`），而 .afa 索引里是 ASCII 写法。
 * 原样查不到时，把全角实心斜杠/数字/字母/全角空格折成 ASCII 再查一次。
 * 只对 ASSET_CG 生效，不动其它资产类型。 */

/* [D576c] 实战里 CG 名有两种“野生形态”，都在这里收口：
 *  1) 原始 GBK/SJIS 字节（不是合法 UTF-8），如 a5 b7 a5 b9 a3 af ...
 *  2) 半角片假名 ｼｽ（U+FF7C/U+FF7D），归档键是全角 シス。
 */
static bool cg_utf8_valid(const char *str)
{
	const unsigned char *p = (const unsigned char*)str;
	while (*p) {
		if (*p < 0x80) { p++; continue; }
		int n = (*p & 0xE0) == 0xC0 ? 1 : (*p & 0xF0) == 0xE0 ? 2 :
		        (*p & 0xF8) == 0xF0 ? 3 : -1;
		if (n < 0)
			return false;
		p++;
		for (int i = 0; i < n; i++, p++) {
			if ((*p & 0xC0) != 0x80)
				return false;
		}
	}
	return true;
}

static const struct { unsigned short half, full; } cg_kana_map[] = {
	{ 0xFF61, 0x3002 },
	{ 0xFF62, 0x300C },
	{ 0xFF63, 0x300D },
	{ 0xFF64, 0x3001 },
	{ 0xFF65, 0x30FB },
	{ 0xFF66, 0x30F2 },
	{ 0xFF67, 0x30A1 },
	{ 0xFF68, 0x30A3 },
	{ 0xFF69, 0x30A5 },
	{ 0xFF6A, 0x30A7 },
	{ 0xFF6B, 0x30A9 },
	{ 0xFF6C, 0x30E3 },
	{ 0xFF6D, 0x30E5 },
	{ 0xFF6E, 0x30E7 },
	{ 0xFF6F, 0x30C3 },
	{ 0xFF70, 0x30FC },
	{ 0xFF71, 0x30A2 },
	{ 0xFF72, 0x30A4 },
	{ 0xFF73, 0x30A6 },
	{ 0xFF74, 0x30A8 },
	{ 0xFF75, 0x30AA },
	{ 0xFF76, 0x30AB },
	{ 0xFF77, 0x30AD },
	{ 0xFF78, 0x30AF },
	{ 0xFF79, 0x30B1 },
	{ 0xFF7A, 0x30B3 },
	{ 0xFF7B, 0x30B5 },
	{ 0xFF7C, 0x30B7 },
	{ 0xFF7D, 0x30B9 },
	{ 0xFF7E, 0x30BB },
	{ 0xFF7F, 0x30BD },
	{ 0xFF80, 0x30BF },
	{ 0xFF81, 0x30C1 },
	{ 0xFF82, 0x30C4 },
	{ 0xFF83, 0x30C6 },
	{ 0xFF84, 0x30C8 },
	{ 0xFF85, 0x30CA },
	{ 0xFF86, 0x30CB },
	{ 0xFF87, 0x30CC },
	{ 0xFF88, 0x30CD },
	{ 0xFF89, 0x30CE },
	{ 0xFF8A, 0x30CF },
	{ 0xFF8B, 0x30D2 },
	{ 0xFF8C, 0x30D5 },
	{ 0xFF8D, 0x30D8 },
	{ 0xFF8E, 0x30DB },
	{ 0xFF8F, 0x30DE },
	{ 0xFF90, 0x30DF },
	{ 0xFF91, 0x30E0 },
	{ 0xFF92, 0x30E1 },
	{ 0xFF93, 0x30E2 },
	{ 0xFF94, 0x30E4 },
	{ 0xFF95, 0x30E6 },
	{ 0xFF96, 0x30E8 },
	{ 0xFF97, 0x30E9 },
	{ 0xFF98, 0x30EA },
	{ 0xFF99, 0x30EB },
	{ 0xFF9A, 0x30EC },
	{ 0xFF9B, 0x30ED },
	{ 0xFF9C, 0x30EF },
	{ 0xFF9D, 0x30F3 },
	{ 0xFF9E, 0x3099 },
	{ 0xFF9F, 0x309A },
};

static char *cg_wide_kana(const char *name)
{
	const unsigned char *p = (const unsigned char*)name;
	size_t cap = strlen(name) * 3 + 1;
	char *out = xmalloc(cap);
	size_t o = 0;
	while (*p) {
		int cp = -1, n = 0;
		if (*p < 0x80) { cp = *p; n = 1; }
		else if ((*p & 0xE0) == 0xC0) { cp = ((*p & 0x1F) << 6) | (p[1] & 0x3F); n = 2; }
		else if ((*p & 0xF0) == 0xE0) { cp = ((*p & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F); n = 3; }
		else { cp = *p; n = 1; }
		for (size_t i = 0; i < sizeof(cg_kana_map)/sizeof(cg_kana_map[0]); i++) {
			if (cg_kana_map[i].half == cp) { cp = cg_kana_map[i].full; break; }
		}
		if (cp < 0x80) {
			out[o++] = cp;
		} else if (cp < 0x800) {
			out[o++] = 0xC0 | (cp >> 6);
			out[o++] = 0x80 | (cp & 0x3F);
		} else {
			out[o++] = 0xE0 | (cp >> 12);
			out[o++] = 0x80 | ((cp >> 6) & 0x3F);
			out[o++] = 0x80 | (cp & 0x3F);
		}
		p += n;
	}
	out[o] = '\0';
	return out;
}

static char *cg_name_normalize(const char *s)
{
	size_t n = strlen(s), o = 0;
	char *out = xmalloc(n + 1);
	bool changed = false;
	for (size_t i = 0; i < n; ) {
		unsigned char c = (unsigned char)s[i];
		if (c == 0xEF && i + 2 < n && (unsigned char)s[i+1] == 0xBC) {
			unsigned char b = (unsigned char)s[i+2];
			if (b == 0x8F) { out[o++] = '/'; i += 3; changed = true; continue; }
			if (b >= 0x90 && b <= 0x99) {
				out[o++] = (char)('0' + (b - 0x90)); i += 3; changed = true; continue;
			}
			if (b >= 0xA1 && b <= 0xBA) {
				out[o++] = (char)('A' + (b - 0xA1)); i += 3; changed = true; continue;
			}
		} else if (c == 0xEF && i + 2 < n && (unsigned char)s[i+1] == 0xBD) {
			unsigned char b = (unsigned char)s[i+2];
			if (b >= 0x81 && b <= 0x9A) {
				out[o++] = (char)('a' + (b - 0x81)); i += 3; changed = true; continue;
			}
		} else if (c == 0xE3 && i + 2 < n && (unsigned char)s[i+1] == 0x80 &&
			   (unsigned char)s[i+2] == 0x80) {
			out[o++] = ' '; i += 3; changed = true; continue;
		}
		out[o++] = s[i++];
	}
	out[o] = '\0';
	if (!changed) { free(out); return NULL; }
	return out;
}

/* 先原样查，失败再归一化查；命中时打一条 [cgnorm] 便于核对。 */
/* 返回归档里真实存在的那个写法（静态缓冲，调用方立即拷贝进 struct string）。 */
static const char *cg_resolve_name(const char *name, int *id_out)
{
	static char buf[2048];
	buf[0] = '\0';

	if (asset_exists_by_name(ASSET_CG, name, id_out)) {
		snprintf(buf, sizeof(buf), "%s", name);
		return buf;
	}

	char *utf = NULL;
	if (!cg_utf8_valid(name)) {
		utf = sjis2utf(name, 0);
		if (asset_exists_by_name(ASSET_CG, utf, id_out)) {
			if (getenv("XSYS4_CGNORM_DBG"))
				NOTICE("[cgutf8] -> '%s'", utf);
			snprintf(buf, sizeof(buf), "%s", utf);
			free(utf);
			return buf;
		}
	}

	const char *src = utf ? utf : name;
	char *wide = cg_wide_kana(src);
	char *norm = cg_name_normalize(src);
	char *wide_norm = cg_name_normalize(wide);
	const char *hit = NULL;

	if (asset_exists_by_name(ASSET_CG, wide, id_out)) {
		hit = wide;
		if (getenv("XSYS4_CGNORM_DBG"))
			NOTICE("[cgkana] '%s' -> '%s'", display_sjis0(name), wide);
	} else if (norm && asset_exists_by_name(ASSET_CG, norm, id_out)) {
		hit = norm;
		if (getenv("XSYS4_CGNORM_DBG"))
			NOTICE("[cgnorm] '%s' -> '%s'", display_sjis0(name), norm);
	} else if (wide_norm && asset_exists_by_name(ASSET_CG, wide_norm, id_out)) {
		hit = wide_norm;
		if (getenv("XSYS4_CGNORM_DBG"))
			NOTICE("[cgwk] '%s' -> '%s'", display_sjis0(name), wide_norm);
	}

	if (hit)
		snprintf(buf, sizeof(buf), "%s", hit);
	free(wide);
	free(norm);
	free(wide_norm);
	free(utf);
	return hit ? buf : NULL;
}

/* [D590] `parts.c` 的直接 SetPartsCG 路径也要用同一套 CG 名解析：
 * 地图 CG 名是 GBK 原始字节，`asset_cg_load_by_name` 直接按 UTF-8
 * 归档键查会失败，表现为 `CGManager.IsExist=1` 但画面仍黑。 */
const char *cg_resolve_name_shared(const char *name, int *id_out)
{
	return cg_resolve_name(name, id_out);
}

static struct parts_construction_process *get_cproc(int parts_no, int state)
{
	return parts_get_construction_process(parts_get(parts_no), state);
}

void parts_cp_op_free(struct parts_cp_op *op)
{
	switch (op->type) {
	case PARTS_CP_CREATE:
	case PARTS_CP_CREATE_PIXEL_ONLY:
	case PARTS_CP_FILL:
	case PARTS_CP_FILL_ALPHA_COLOR:
	case PARTS_CP_FILL_AMAP:
	case PARTS_CP_FILL_WITH_ALPHA:
	case PARTS_CP_DRAW_RECT:
	case PARTS_CP_DRAW_LINE:
	case PARTS_CP_GRAY_FILTER:
		break;
	case PARTS_CP_CG:
		free_string(op->cg.name);
		break;
	case PARTS_CP_DRAW_CUT_CG:
	case PARTS_CP_COPY_CUT_CG:
		free_string(op->cut_cg.cg_name);
		break;
	case PARTS_CP_DRAW_TEXT:
	case PARTS_CP_COPY_TEXT:
		free_string(op->text.text);
		break;
	}
	free(op);
}

void parts_add_cp_op(struct parts_construction_process *cproc, struct parts_cp_op *op)
{
	TAILQ_INSERT_TAIL(&cproc->ops, op, entry);
}

bool PE_ClearPartsConstructionProcess(int parts_no, int state);

bool PE_AddCreateToPartsConstructionProcess(int parts_no, int w, int h, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_CREATE;
	op->create.w = w;
	op->create.h = h;
	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddCreatePixelOnlyToPartsConstructionProcess(int parts_no, int w, int h, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_CREATE_PIXEL_ONLY;
	op->create.w = w;
	op->create.h = h;
	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddCreateCGToProcess(int parts_no, struct string *cg_name, int state)
{
	if (!parts_state_valid(--state))
		return false;

	const char *cg_ok = cg_resolve_name(cg_name->text, NULL);
	if (!cg_ok) {
		/* [D576c] 名字到底以什么字节存在内存里（UTF-8 还是原始 GBK）。 */
		if (getenv("XSYS4_CG_HEX_DBG")) {
			const unsigned char *p = (const unsigned char*)cg_name->text;
			char hx[128] = {0};
			for (size_t i = 0; i < 20 && p[i]; i++)
				snprintf(hx + i*3, 4, "%02x ", p[i]);
			NOTICE("[cghex] len=%zu bytes=%s", strlen(cg_name->text), hx);
		}
		WARNING("Invalid CG name: %s", display_sjis0(cg_name->text));
		return false;
	}

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_CG;
	op->cg.name = make_string(cg_ok, strlen(cg_ok));
	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddFillToPartsConstructionProcess(int parts_no, int x, int y, int w, int h, int r, int g, int b, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_FILL;
	op->fill = (struct parts_cp_fill) {
		.x = x, .y = y, .w = w, .h = h,
		.r = r, .g = g, .b = b, .a = 255
	};

	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddFillAlphaColorToPartsConstructionProcess(int parts_no, int x, int y, int w, int h, int r, int g, int b, int a, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_FILL_ALPHA_COLOR;
	op->fill = (struct parts_cp_fill) {
		.x = x, .y = y, .w = w, .h = h,
		.r = r, .g = g, .b = b, .a = a
	};

	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddFillAMapToPartsConstructionProcess(int parts_no, int x, int y, int w, int h, int a, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_FILL_AMAP;
	op->fill = (struct parts_cp_fill) {
		.x = x, .y = y, .w = w, .h = h,
		.r = 0, .g = 0, .b = 0, .a = a
	};

	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddFillWithAlphaToPartsConstructionProcess(int parts_no, int x, int y, int w, int h,
		int r, int g, int b, int a, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_FILL_WITH_ALPHA;
	op->fill = (struct parts_cp_fill) {
		.x = x, .y = y, .w = w, .h = h,
		.r = r, .g = g, .b = b, .a = a
	};

	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddFillGradationHorizonToPartsConstructionProcess(int parts_no, int x, int y, int w, int h,
		int top_r, int top_g, int top_b, int bot_r, int bot_g, int bot_b, int state);

bool PE_AddDrawRectToPartsConstructionProcess(int parts_no, int x, int y, int w, int h,
		int r, int g, int b, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_DRAW_RECT;
	op->fill = (struct parts_cp_fill) {
		.x = x, .y = y, .w = w, .h = h,
		.r = r, .g = g, .b = b, .a = 255
	};

	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddDrawLineToPartsConstructionProcess(int parts_no, int x0, int y0, int x1, int y1,
		int r, int g, int b, int a, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	if (!cproc)
		return false;
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_DRAW_LINE;
	op->line = (struct parts_cp_line) {
		.x0 = x0, .y0 = y0, .x1 = x1, .y1 = y1,
		.r = r, .g = g, .b = b, .a = a
	};
	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddDrawCutCGToPartsConstructionProcess(int parts_no, struct string *cg_name,
		int dx, int dy, int dw, int dh, int sx, int sy, int sw, int sh, int interp_type, int state)
{
	if (!parts_state_valid(--state))
		return false;

	const char *cg_ok = cg_resolve_name(cg_name->text, NULL);
	if (!cg_ok) {
		/* [D576c] 名字到底以什么字节存在内存里（UTF-8 还是原始 GBK）。 */
		if (getenv("XSYS4_CG_HEX_DBG")) {
			const unsigned char *p = (const unsigned char*)cg_name->text;
			char hx[128] = {0};
			for (size_t i = 0; i < 20 && p[i]; i++)
				snprintf(hx + i*3, 4, "%02x ", p[i]);
			NOTICE("[cghex] len=%zu bytes=%s", strlen(cg_name->text), hx);
		}
		WARNING("Invalid CG name: %s", display_sjis0(cg_name->text));
		return false;
	}

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_DRAW_CUT_CG;
	op->cut_cg = (struct parts_cp_cut_cg) {
		.cg_name = make_string(cg_ok, strlen(cg_ok)),
		.dx = dx, .dy = dy, .dw = dw, .dh = dh,
		.sx = sx, .sy = sy, .sw = sw, .sh = sh,
		.interp_type = interp_type
	};

	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddCopyCutCGToPartsConstructionProcess(int parts_no, struct string *cg_name,
		int dx, int dy, int dw, int dh, int sx, int sy, int sw, int sh, int interp_type, int state)
{
	if (!parts_state_valid(--state))
		return false;

	const char *cg_ok = cg_resolve_name(cg_name->text, NULL);
	if (!cg_ok) {
		/* [D576c] 名字到底以什么字节存在内存里（UTF-8 还是原始 GBK）。 */
		if (getenv("XSYS4_CG_HEX_DBG")) {
			const unsigned char *p = (const unsigned char*)cg_name->text;
			char hx[128] = {0};
			for (size_t i = 0; i < 20 && p[i]; i++)
				snprintf(hx + i*3, 4, "%02x ", p[i]);
			NOTICE("[cghex] len=%zu bytes=%s", strlen(cg_name->text), hx);
		}
		WARNING("Invalid CG name: %s", display_sjis0(cg_name->text));
		return false;
	}

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_COPY_CUT_CG;
	op->cut_cg = (struct parts_cp_cut_cg) {
		.cg_name = make_string(cg_ok, strlen(cg_ok)),
		.dx = dx, .dy = dy, .dw = dw, .dh = dh,
		.sx = sx, .sy = sy, .sw = sw, .sh = sh,
		.interp_type = interp_type
	};

	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddGrayFilterToPartsConstructionProcess(int parts_no, int x, int y, int w, int h,
		bool full_size, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_GRAY_FILTER;
	op->filter = (struct parts_cp_filter) {
		.x = x, .y = y, .w = w, .h = h,
		.full_size = full_size
	};

	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddAddFilterToPartsConstructionProcess(int parts_no, int x, int y, int w, int h,
		int r, int g, int b, bool full_size, int state);
bool PE_AddMulFilterToPartsConstructionProcess(int parts_no, int x, int y, int w, int h,
		int r, int g, int b, bool full_size, int state);
bool PE_AddDrawLineToPartsConstructionProcess(int parts_no, int x1, int y1, int x2, int y2,
		int r, int g, int b, int a, int state);

static bool add_text_to_cproc(int parts_no, int x, int y, struct string *text,
		int type, int size, int r, int g, int b, float bold_weight,
		int edge_r, int edge_g, int edge_b, float edge_weight,
		int char_space, int line_space, int state, enum parts_cp_op_type op_type)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = op_type;
	op->text = (struct parts_cp_text) {
		.text = string_dup(text),
		.x = x,
		.y = y,
		.line_space = line_space,
		.style = {
			.face = type,
			.size = size,
			.bold_width = bold_weight,
			.weight = 0,
			.edge_left = edge_weight,
			.edge_up = edge_weight,
			.edge_right = edge_weight,
			.edge_down = edge_weight,
			.color = { r, g, b, 255 },
			.edge_color = { edge_r, edge_g, edge_b, 255 },
			.scale_x = 1.0f,
			.space_scale_x = 1.0f,
			.font_spacing = char_space
		}
	};

	parts_add_cp_op(get_cproc(parts_no, state), op);
	return true;

}


bool PE_AddDrawTextToPartsConstructionProcess(int parts_no, int x, int y, struct string *text,
		int type, int size, int r, int g, int b, float bold_weight,
		int edge_r, int edge_g, int edge_b, float edge_weight,
		int char_space, int line_space, int state)
{
	return add_text_to_cproc(parts_no, x, y, text, type, size, r, g, b, bold_weight,
			edge_r, edge_g, edge_b, edge_weight, char_space, line_space, state,
			PARTS_CP_DRAW_TEXT);
}

bool PE_AddCopyTextToPartsConstructionProcess(int parts_no, int x, int y, struct string *text,
		int type, int size, int r, int g, int b, float bold_weight,
		int edge_r, int edge_g, int edge_b, float edge_weight,
		int char_space, int line_space, int state)
{
	return add_text_to_cproc(parts_no, x, y, text, type, size, r, g, b, bold_weight,
			edge_r, edge_g, edge_b, edge_weight, char_space, line_space, state,
			PARTS_CP_COPY_TEXT);
}

static bool build_create(struct parts *parts, struct parts_construction_process *cproc,
		struct parts_cp_create *op)
{
	gfx_delete_texture(&cproc->common.texture);
	gfx_init_texture_rgba(&cproc->common.texture, op->w, op->h, (SDL_Color){0,0,0,255});
	/* [D184] 探针：Create 是合成队列的第一步，它一旦 return false，
	 * `parts_build_construction_process` 会中止后续全部 op。 */
	if (getenv("XSYS4_CONSTRUCT_DBG"))
		NOTICE("[cproc] create %dx%d tex=%u (%dx%d)", op->w, op->h,
		       cproc->common.texture.handle,
		       cproc->common.texture.w, cproc->common.texture.h);
	if (!cproc->common.texture.handle)
		return false;
	parts_set_dims(parts, &cproc->common, op->w, op->h);
	return true;
}

static bool build_create_pixel_only(struct parts *parts, struct parts_construction_process *cproc,
		struct parts_cp_create *op)
{
	gfx_delete_texture(&cproc->common.texture);
	gfx_init_texture_rgb(&cproc->common.texture, op->w, op->h, (SDL_Color){0,0,0,255});
	if (!cproc->common.texture.handle)
		return false;
	parts_set_dims(parts, &cproc->common, op->w, op->h);
	return true;
}

static bool build_cg(struct parts *parts, struct parts_construction_process *cproc, struct parts_cp_cg *op)
{
	struct cg *cg = asset_cg_load_by_name(op->name->text, NULL);
	if (!cg)
		return false;
	gfx_delete_texture(&cproc->common.texture);
	gfx_init_texture_with_cg(&cproc->common.texture, cg);
	parts_set_dims(parts, &cproc->common, cg->metrics.w, cg->metrics.h);
	cg_free(cg);
	return true;
}

static bool build_fill(struct parts_construction_process *cproc, struct parts_cp_fill *op)
{
	if (!cproc->common.texture.handle)
		return false;
	gfx_fill(&cproc->common.texture, op->x, op->y, op->w, op->h, op->r, op->g, op->b);
	return true;
}

static bool build_fill_alpha_color(struct parts_construction_process *cproc, struct parts_cp_fill *op)
{
	if (!cproc->common.texture.handle)
		return false;
	gfx_fill_alpha_color(&cproc->common.texture, op->x, op->y, op->w, op->h, op->r, op->g, op->b, op->a);
	return true;
}

static bool build_fill_amap(struct parts_construction_process *cproc, struct parts_cp_fill *op)
{
	if (!cproc->common.texture.handle)
		return false;
	gfx_fill_amap(&cproc->common.texture, op->x, op->y, op->w, op->h, op->a);
	return true;
}

static bool build_fill_with_alpha(struct parts_construction_process *cproc, struct parts_cp_fill *op)
{
	if (!cproc->common.texture.handle)
		return false;
	gfx_fill_with_alpha(&cproc->common.texture, op->x, op->y, op->w, op->h, op->r, op->g, op->b, op->a);
	return true;
}

static bool build_draw_rect(struct parts_construction_process *cproc, struct parts_cp_fill *op)
{
	if (!cproc->common.texture.handle)
		return false;
	int x2 = op->x + op->w - 1;
	int y2 = op->y + op->h - 1;
	gfx_draw_line(&cproc->common.texture, op->x, op->y, x2, op->y, op->r, op->g, op->b);
	gfx_draw_line(&cproc->common.texture, op->x, op->y, op->x, y2, op->r, op->g, op->b);
	gfx_draw_line(&cproc->common.texture, x2, op->y, x2, y2, op->r, op->g, op->b);
	gfx_draw_line(&cproc->common.texture, op->x, y2, x2, y2, op->r, op->g, op->b);
	return true;
}

/* [D383] 一条线段。矩形框那套本来也是用 `gfx_draw_line` 画四条边，
 * 所以这里直接复用，不需要新的渲染原语。 */
static bool build_draw_line(struct parts_construction_process *cproc, struct parts_cp_line *op)
{
	if (!cproc->common.texture.handle)
		return false;
	gfx_draw_line(&cproc->common.texture, op->x0, op->y0, op->x1, op->y1,
		      op->r, op->g, op->b);
	return true;
}

static bool build_draw_cut_cg(struct parts_construction_process *cproc, struct parts_cp_cut_cg *op)
{
	if (!cproc->common.texture.handle) {
		if (getenv("XSYS4_CONSTRUCT_DBG"))
			NOTICE("[cproc] draw_cut_cg SKIP tex=0 cg='%s'",
			       display_sjis0(op->cg_name->text));
		return false;
	}

	struct cg *cg = asset_cg_load_by_name(op->cg_name->text, NULL);
	if (!cg) {
		WARNING("CG load failed: %s", display_utf0(op->cg_name->text));
		return false;
	}

	Texture src;
	gfx_init_texture_with_cg(&src, cg);
	cg_free(cg);

	/* [D184] cmd=29（SetDrawCG）的 dw/dh 是 0 —— 尺寸在 CG 本身，不在参数里。
	 * 原来直接把 0 传给 stretch，等于什么都没画；卡片 171 次绘制全落空。 */
	int dw = op->dw > 0 ? op->dw : src.w;
	int dh = op->dh > 0 ? op->dh : src.h;
	int sw = op->sw > 0 ? op->sw : src.w;
	int sh = op->sh > 0 ? op->sh : src.h;
	gfx_copy_stretch_blend_amap(&cproc->common.texture, op->dx, op->dy, dw, dh,
			&src, op->sx, op->sy, sw, sh);
	gfx_delete_texture(&src);
	return true;
}

static bool build_copy_cut_cg(struct parts_construction_process *cproc, struct parts_cp_cut_cg *op)
{
	if (!cproc->common.texture.handle)
		return false;

	struct cg *cg = asset_cg_load_by_name(op->cg_name->text, NULL);
	assert(cg);

	Texture src;
	gfx_init_texture_with_cg(&src, cg);
	cg_free(cg);

	int dw = op->dw > 0 ? op->dw : src.w;
	int dh = op->dh > 0 ? op->dh : src.h;
	int sw = op->sw > 0 ? op->sw : src.w;
	int sh = op->sh > 0 ? op->sh : src.h;
	gfx_copy_stretch_with_alpha_map(&cproc->common.texture, op->dx, op->dy, dw, dh,
			&src, op->sx, op->sy, sw, sh);
	gfx_delete_texture(&src);
	return true;
}

static bool build_draw_text(struct parts_construction_process *cproc, struct parts_cp_text *op)
{
	if (!cproc->common.texture.handle)
		return false;
	gfx_render_text(&cproc->common.texture, op->x, op->y, op->text->text, &op->style, true);
	return true;
}

static bool build_copy_text(struct parts_construction_process *cproc, struct parts_cp_text *op)
{
	if (!cproc->common.texture.handle)
		return false;
	int w = ceilf(gfx_size_text (&op->style, op->text->text));
	int h = ceilf(op->style.size + op->style.edge_up + op->style.edge_down);
	gfx_fill_with_alpha(&cproc->common.texture, op->x, op->y, w, h,
			op->style.edge_color.r, op->style.edge_color.g, op->style.edge_color.b, 0);
	gfx_render_text(&cproc->common.texture, op->x, op->y, op->text->text, &op->style, false);
	return true;
}

static bool build_gray_filter(struct parts_construction_process *cproc, struct parts_cp_filter *op)
{
	if (!cproc->common.texture.handle)
		return false;
	int x = op->x, y = op->y, w = op->w, h = op->h;
	if (op->full_size) {
		x = 0; y = 0;
		w = cproc->common.texture.w;
		h = cproc->common.texture.h;
	}

	gfx_copy_grayscale(&cproc->common.texture, x, y, &cproc->common.texture, x, y, w, h);
	return true;
}

bool parts_build_construction_process(struct parts *parts,
		struct parts_construction_process *cproc)
{
	struct parts_cp_op *op;
	TAILQ_FOREACH(op, &cproc->ops, entry) {
		switch (op->type) {
		case PARTS_CP_CREATE:
			if (!build_create(parts, cproc, &op->create))
				return false;
			break;
		case PARTS_CP_CREATE_PIXEL_ONLY:
			if (!build_create_pixel_only(parts, cproc, &op->create))
				return false;
			break;
		case PARTS_CP_CG:
			if (!build_cg(parts, cproc, &op->cg))
				return false;
			break;
		case PARTS_CP_FILL:
			if (!build_fill(cproc, &op->fill))
				return false;
			break;
		case PARTS_CP_FILL_ALPHA_COLOR:
			if (!build_fill_alpha_color(cproc, &op->fill))
				return false;
			break;
		case PARTS_CP_FILL_AMAP:
			if (!build_fill_amap(cproc, &op->fill))
				return false;
			break;
		case PARTS_CP_FILL_WITH_ALPHA:
			if (!build_fill_with_alpha(cproc, &op->fill))
				return false;
			break;
		case PARTS_CP_DRAW_RECT:
			if (!build_draw_rect(cproc, &op->fill))
				return false;
			break;
		case PARTS_CP_DRAW_LINE:
			if (!build_draw_line(cproc, &op->line))
				return false;
			break;
		case PARTS_CP_DRAW_CUT_CG:
			if (!build_draw_cut_cg(cproc, &op->cut_cg))
				return false;
			break;
		case PARTS_CP_COPY_CUT_CG:
			if (!build_copy_cut_cg(cproc, &op->cut_cg))
				return false;
			break;
		case PARTS_CP_DRAW_TEXT:
			if (!build_draw_text(cproc, &op->text))
				return false;
			break;
		case PARTS_CP_COPY_TEXT:
			if (!build_copy_text(cproc, &op->text))
				return false;
			break;
		case PARTS_CP_GRAY_FILTER:
			if (!build_gray_filter(cproc, &op->filter))
				return false;
			break;
		}
	}
	/* [D185] `XSYS4_CONSTRUCT_DBG=2`：把合成结果导成 PNG。判断"CG 有没有
	 * 画进 texture"不能只看部件可见性——部件可能显示的是另一张图，或者
	 * 混合进了一个 alpha 很低的底。直接看像素最硬。 */
	if (getenv("XSYS4_CONSTRUCT_DBG") &&
	    getenv("XSYS4_CONSTRUCT_DBG")[0] == '2') {
		static int dumped;
		if (dumped < 6 && cproc->common.texture.handle &&
		    cproc->common.texture.w >= 200 && cproc->common.texture.h >= 300) {
			char path[64];
			snprintf(path, sizeof(path), "/tmp/cproc_%d.png", dumped);
			gfx_save_texture(&cproc->common.texture, path, ALCG_PNG);
			NOTICE("[cproc] dump %s (%dx%d)", path,
			       cproc->common.texture.w, cproc->common.texture.h);
			dumped++;
		}
	}
	parts_dirty(parts);
	return true;
}

bool PE_BuildPartsConstructionProcess(int parts_no, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts *parts = parts_get(parts_no);
	struct parts_construction_process *cproc = parts_get_construction_process(parts, state);
	/* [D183] Build 是 AIN 的 **HLL 导出**，`XSYS4_CALL_TRACE` 追不到它
	 * （那个探针挂在 `_function_call` 上）。要回答"合成队列建了没人构建"，
	 * 只能在这里打。 */
	if (getenv("XSYS4_CONSTRUCT_DBG")) {
		int n = 0;
		if (cproc) {
			struct parts_cp_op *op;
			TAILQ_FOREACH(op, &cproc->ops, entry)
				n++;
		}
		int mt = 0;
		struct parts_motion *m;
		TAILQ_FOREACH(m, &parts->motion, entry)
			mt |= (1 << m->type);
		NOTICE("[cproc] build parts=%d state=%d ps=%d type=%d a=%d la=%d motions=0x%x ops=%d",
		       parts_no, state, parts->state, parts->states[state].type,
		       (int)parts->global.alpha, (int)parts->local.alpha, mt, n);
	}
	return parts_build_construction_process(parts, cproc);
}

/* [D146] `Parts_BuildPartsConstructionProcessThread`：Rance10 用它合成卡片
 * 正面（`CardConstructorFront::CreateWithAtk` → `PlayerCardFlipView@Load`）。
 * 真实语义是把合成丢进后台线程，调用方随后轮询
 * `Parts_GetPartsConstructionProcessCount` 等它做完。
 *
 * 我们不做线程（GL 上下文不是线程安全的，而且在 llvmpipe 下这点小合成
 * 的耗时可以忽略）：同步建完，count 立刻变 0，轮询循环第一轮就退出。
 * 副作用是主线程多花几毫秒，换来完全确定的时序。 */
bool PE_BuildPartsConstructionProcessThread(int parts_no, int state)
{
	return PE_BuildPartsConstructionProcess(parts_no, state);
}

int PE_GetPartsConstructionProcessCount(int parts_no, int state)
{
	if (!parts_state_valid(--state))
		return 0;
	struct parts *parts = parts_get(parts_no);
	struct parts_construction_process *cproc = parts_get_construction_process(parts, state);
	if (!cproc)
		return 0;
	int n = 0;
	struct parts_cp_op *op;
	TAILQ_FOREACH(op, &cproc->ops, entry)
		n++;
	return n;
}

bool parts_clear_construction_process(struct parts_construction_process *cproc)
{
	while (!TAILQ_EMPTY(&cproc->ops)) {
		struct parts_cp_op *op = TAILQ_FIRST(&cproc->ops);
		TAILQ_REMOVE(&cproc->ops, op, entry);
		parts_cp_op_free(op);
	}
	return true;
}

bool PE_ClearPartsConstructionProcess(int parts_no, int state)
{
	if (!parts_state_valid(--state))
		return false;
	struct parts *parts = parts_get(parts_no);
	struct parts_construction_process *cproc = parts_get_construction_process(parts, state);
	return parts_clear_construction_process(cproc);
}

bool PE_SetPartsConstructionSurfaceArea(int parts_no, int x, int y, int w, int h, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts *parts = parts_get(parts_no);
	struct parts_construction_process *cproc = parts_get_construction_process(parts, state);
	parts_set_surface_area(parts, &cproc->common, x, y, w, h);
	return true;
}
