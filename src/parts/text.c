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

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "system4.h"
#include "system4/string.h"
#include "system4/utfsjis.h"

#include "xsystem4.h"
#include "parts_internal.h"

static int extract_sjis_char(const char *src, char *dst)
{
	if (SJIS_2BYTE(*src)) {
		dst[0] = src[0];
		dst[1] = src[1];
		dst[2] = '\0';
		return 2;
	}
	dst[0] = src[0];
	dst[1] = '\0';
	return 1;
}

struct string *parts_text_line_get(struct parts_text_line *line)
{
	struct string *s = make_string("", 0);
	for (int i = 0; i < line->nr_chars; i++) {
		string_append_cstr(&s, line->chars[i].ch, strlen(line->chars[i].ch));
	}
	return s;
}

struct string *parts_text_get(struct parts_text *t)
{
	struct string *s = make_string("", 0);
	for (int i = 0; i < t->nr_lines; i++) {
		if (i > 0)
			string_push_back(&s, '\n');
		struct parts_text_line *line = &t->lines[i];
		for (int i = 0; i < line->nr_chars; i++) {
			string_append_cstr(&s, line->chars[i].ch, strlen(line->chars[i].ch));
		}
	}
	return s;
}

static Point text_style_offset(struct text_style *ts)
{
	int x = max(ts->bold_width, ts->edge_left) * ts->scale_x;
	int y = max(ts->bold_width, ts->edge_up);
	return (Point){x,y};
}

static const char *parts_text_append_char(struct parts_text *t, const char *str)
{
	if (*str == '\n') {
		t->lines = xrealloc_array(t->lines, t->nr_lines, t->nr_lines + 1,
				sizeof(struct parts_text_line));
		t->lines[t->nr_lines].height = text_style_height(&t->ts);
		t->nr_lines++;
		return str + 1;
	}

	struct parts_text_line *line = &t->lines[t->nr_lines - 1];
	line->chars = xrealloc_array(line->chars, line->nr_chars, line->nr_chars + 1,
			sizeof(struct parts_text_char));
	struct parts_text_char *ch = &line->chars[line->nr_chars++];

	ch->off = text_style_offset(&t->ts);
	int len = extract_sjis_char(str, ch->ch);
	int width = gfx_size_char(&t->ts, ch->ch);
	int height = text_style_height(&t->ts);
	gfx_init_texture_rgba(&ch->t, width, height, (SDL_Color){0,0,0,0});
	ch->advance = ceilf(gfx_render_textf(&ch->t, 0, 0, ch->ch, &t->ts, false));
	line->width += ch->advance;
	line->height = max(line->height, height);
	return str + len;
}

void parts_text_append(struct parts *parts, struct parts_text *t, struct string *text)
{
	if (!t->nr_lines) {
		t->lines = xcalloc(1, sizeof(struct parts_text_line));
		t->nr_lines = 1;
	}

	const char *msgp = text->text;
	SDL_Color saved_color = t->ts.color;
	while (*msgp) {
		/* System4 的内联颜色标记 `[r,g,b]`：吃掉标记并把后续字符着色。 */
		if (*msgp == '[') {
			const char *p = msgp + 1;
			int v[3] = {0};
			bool ok = true;
			for (int k = 0; k < 3 && ok; k++) {
				char *end = NULL;
				long n = strtol(p, &end, 10);
				if (end == p) { ok = false; break; }
				v[k] = (int)n;
				p = end;
				while (*p == ' ') p++;
				if (k < 2) {
					if (*p == ',') p++;
					else ok = false;
				}
			}
			if (ok && *p == ']') {
				t->ts.color = (SDL_Color){ v[0], v[1], v[2], 255 };
				msgp = p + 1;
				continue;
			}
		}
		msgp = parts_text_append_char(t, msgp);
	}
	t->ts.color = saved_color;

	// 算出文本的尺寸
	float f_width = 0;
	int height = 0;
	for (int i = 0; i < t->nr_lines; i++) {
		f_width = max(f_width, t->lines[i].width);
		if (i > 0)
			height += t->line_space;
		height += t->lines[i].height;
	}
	int width = ceilf(f_width);
	if (!width || !height) {
		/* [D510] 「设置项没有文字」的直接判据：文字设进去了，
		 * 但度量结果是 0 → parts_set_dims 不执行 → 渲染无尺寸。
		 * 打印字号/面/行数/首字符宽度，用来区分「字体没加载」
		 * 与「字符表为空」。 */
		if (getenv("XSYS4_TEXT_DIM_DBG")) {
			static int n;
			if (n++ < 200)
				NOTICE("[txd] no=%d w=%d h=%d lines=%d size=%.1f face=%d "
				       "chars=%d txt='%s'",
				       parts->no, width, height, t->nr_lines,
				       t->ts.size, (int)t->ts.face,
				       t->nr_lines ? t->lines[0].nr_chars : 0,
				       text->text ? text->text : "");
		}
		return;
	}

	parts_set_dims(parts, &t->common, width, height);
}

void parts_text_free(struct parts_text *t)
{
	gfx_delete_texture(&t->common.texture);
	for (int i = 0; i < t->nr_lines; i++) {
		struct parts_text_line *line = &t->lines[i];
		for (int i = 0; i < line->nr_chars; i++) {
			gfx_delete_texture(&line->chars[i].t);
		}
		free(line->chars);
	}
	free(t->lines);
	t->lines = NULL;
	t->nr_lines = 0;
}

/* 用户组件 (component type 15) 的文字：独立于 parts 状态的字形缓存。
 * 不调用 parts_text_append()，因为那条路径会用文字尺寸覆盖 parts 的尺寸
 * —— 用户组件的尺寸来自 EX 的「幅Ｗ」，不能被文字度量改掉。 */
void parts_uc_text_build(struct parts_text *t, const char *label, float size, SDL_Color color)
{
	memset(t, 0, sizeof(*t));
	if (!label || !*label)
		return;
	t->ts = *parts_default_text_style();
	t->ts.size = size;
	t->ts.color = color;
	t->ts.font_size = NULL;
	t->lines = xcalloc(1, sizeof(struct parts_text_line));
	t->nr_lines = 1;
	const char *p = label;
	while (*p)
		p = parts_text_append_char(t, p);
}

int parts_uc_text_width(struct parts_text *t)
{
	int w = 0;
	for (unsigned i = 0; i < t->nr_lines; i++)
		w = max(w, t->lines[i].width);
	return w;
}

int parts_uc_text_height(struct parts_text *t)
{
	int h = 0;
	for (unsigned i = 0; i < t->nr_lines; i++) {
		if (i > 0)
			h += t->line_space;
		h += t->lines[i].height;
	}
	return h;
}

static void parts_text_rerender(struct parts *parts, struct parts_text *t)
{
	if (!t->nr_lines)
		return;
	struct string *text = parts_text_get(t);
	parts_text_free(t);
	t->ts.font_size = NULL; // clear cached font
	t->lines = NULL;
	t->nr_lines = 0;
	parts_text_append(parts, t, text);
	free_string(text);
	parts_dirty(parts);
}

static void parts_text_clear(struct parts *parts, int state)
{
	struct parts_text *text = parts_get_text(parts, state);
	parts_text_free(text);
	text->lines = NULL;
	text->nr_lines = 0;
	text->cursor.x = 0;
	text->cursor.y = 0;
}

bool PE_SetText(int parts_no, struct string *text, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts *parts = parts_get(parts_no);
	/* [D498 探针] XSYS4_TEXT_SET_DBG=1：设置界面标签空白——
	 * 看每笔 SetText 写给了哪个件、内容、以及该件当前的可见性/位置。 */
	if (getenv("XSYS4_TEXT_SET_DBG")) {
		static int n;
		if (n++ < 600)
			NOTICE("[stx] no=%d st=%d vis=%d a=%d pos=(%d,%d) wh=%dx%d text=\"%s\"",
			       parts_no, state + 1, (int)parts->global.show,
			       (int)parts->global.alpha,
			       parts->global.pos.x, parts->global.pos.y,
			       parts->states[parts->state].common.w,
			       parts->states[parts->state].common.h,
			       text ? text->text : "(null)");
	}
	parts_text_clear(parts, state);
	parts_text_append(parts, parts_get_text(parts, state), text);
	/* 记录原文供渲染层做"是否与内建控件标签重复"的判定。 */
	free(parts->text_plain);
	parts->text_plain = text ? strdup(text->text) : NULL;
	return true;
}

struct string *PE_GetText(int parts_no, int state)
{
	if (!parts_state_valid(--state))
		return NULL;

	return parts_text_get(parts_get_text(parts_get(parts_no), state));
}

bool PE_AddPartsText(int parts_no, struct string *text, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts *parts = parts_get(parts_no);
	parts_text_append(parts, parts_get_text(parts, state), text);
	return true;
}

bool PE_SetPartsTextSurfaceArea(int parts_no, int x, int y, int w, int h, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts *parts = parts_get(parts_no);
	struct parts_text *text = parts_get_text(parts, state);
	parts_set_surface_area(parts, &text->common, x, y, w, h);
	return true;
}

//bool PE_DeletePartsTopTextLine(int PartsNumber, int State);

bool PE_SetFont(int parts_no, int type, int size, int r, int g, int b, float bold_weight, int edge_r, int edge_g, int edge_b, float edge_weight, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts *parts = parts_get(parts_no);
	struct parts_text *text = parts_get_text(parts, state);
	text->ts.face = type;
	text->ts.size = size;
	text->ts.color = (SDL_Color) { r, g, b, 255 };
	text->ts.weight = bold_weight * 1000;
	text->ts.edge_color = (SDL_Color) { edge_r, edge_g, edge_b, 255 };
	text_style_set_edge_width(&text->ts, edge_weight);
	text->ts.bold_width = bold_weight;
	parts_text_rerender(parts, text);
	return true;
}

bool PE_SetPartsFontType(int parts_no, int type, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts *parts = parts_get(parts_no);
	struct parts_text *text = parts_get_text(parts, state);
	if (text->ts.face == type)
		return true;
	text->ts.face = type;
	parts_text_rerender(parts, text);
	return true;
}

bool PE_SetPartsFontSize(int parts_no, int size, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts *parts = parts_get(parts_no);
	struct parts_text *text = parts_get_text(parts, state);
	if (text->ts.size == size)
		return true;
	text->ts.size = size;
	parts_text_rerender(parts, text);
	return true;
}

bool PE_SetPartsFontColor(int parts_no, int r, int g, int b, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts *parts = parts_get(parts_no);
	struct parts_text *text = parts_get_text(parts, state);
	SDL_Color color = { r, g, b, 255 };
	if (!memcmp(&text->ts.color, &color, sizeof(SDL_Color)))
		return true;
	text->ts.color = color;
	parts_text_rerender(parts, text);
	return true;
}

bool PE_SetPartsFontBoldWeight(int parts_no, float bold_weight, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts *parts = parts_get(parts_no);
	struct parts_text *text = parts_get_text(parts, state);
	if (text->ts.bold_width == bold_weight)
		return true;
	text->ts.bold_width = bold_weight;
	parts_text_rerender(parts, text);
	return true;
}

bool PE_SetPartsFontEdgeColor(int parts_no, int r, int g, int b, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts *parts = parts_get(parts_no);
	struct parts_text *text = parts_get_text(parts, state);
	SDL_Color color = { r, g, b, 255 };
	if (!memcmp(&text->ts.edge_color, &color, sizeof(SDL_Color)))
		return true;
	text->ts.edge_color = color;
	parts_text_rerender(parts, text);
	return true;
}

bool PE_SetPartsFontEdgeWeight(int parts_no, float edge_weight, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts *parts = parts_get(parts_no);
	struct parts_text *text = parts_get_text(parts, state);
	float old_left = text->ts.edge_left;
	float old_up = text->ts.edge_up;
	float old_right = text->ts.edge_right;
	float old_down = text->ts.edge_down;
	text_style_set_edge_width(&text->ts, edge_weight);
	if (text->ts.edge_left == old_left && text->ts.edge_up == old_up &&
	    text->ts.edge_right == old_right && text->ts.edge_down == old_down)
		return true;
	parts_text_rerender(parts, text);
	return true;
}

/* PE_SetTextCharSpace / PE_SetTextLineSpace 存下的字符/行间距。
 * 部件不存在或不是文本状态时读作 0，
 * 与渲染器「不额外加间距」的默认一致。 */
int PE_GetTextCharSpace(int parts_no, int state)
{
	if (!parts_state_valid(--state))
		return 0;
	struct parts *parts = parts_try_get(parts_no);
	if (!parts)
		return 0;
	return parts->states[state].text.ts.font_spacing;
}

int PE_GetTextLineSpace(int parts_no, int state)
{
	if (!parts_state_valid(--state))
		return 0;
	struct parts *parts = parts_try_get(parts_no);
	if (!parts)
		return 0;
	return parts->states[state].text.line_space;
}

/* [D294] 文本排版原点，来自 EX 的 `文本エリア = (x, y, 0, 0)`。 */
void PE_SetTextArea(int parts_no, int x, int y)
{
	struct parts *parts = parts_get(parts_no);
	if (parts->states[parts->state].type != PARTS_TEXT)
		return;
	struct parts_text *t = &parts->states[parts->state].text;
	t->area_x = x;
	t->area_y = y;
	parts_component_dirty(parts);
}

bool PE_SetTextCharSpace(int parts_no, int char_space, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts *parts = parts_get(parts_no);
	struct parts_text *text = parts_get_text(parts, state);
	if (text->ts.font_spacing == char_space)
		return true;
	text->ts.font_spacing = char_space;
	parts_text_rerender(parts, text);
	return true;
}

bool PE_SetTextLineSpace(int parts_no, int line_space, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts *parts = parts_get(parts_no);
	struct parts_text *text = parts_get_text(parts, state);
	if (text->line_space == line_space)
		return true;
	text->line_space = line_space;
	parts_text_rerender(parts, text);
	return true;
}



/* [D396] 字体 getter。
 *
 * 与 `PE_SetPartsFont*` 成对：AIN 的存档流程是「存前逐个 Get 出来、读后逐个
 * Set 回去」，所以 getter 必须返回当前真实生效的样式，不能写死默认值。
 *
 * 用 **peek** 语义：只有该状态本来就是 PARTS_TEXT 时才读它的 `ts`；
 * 否则读 `parts_get_text()` 会把状态强制重置成 TEXT（`parts_state_reset`
 * 会释放原渲染资源），一个 getter 不该改变部件形态。
 * 查不到时返回 `parts_default_text_style()` —— 即该部件此刻实际用的样式。
 */
static struct text_style *peek_text_style(struct parts *parts, int state)
{
	if (!parts || !parts_state_valid(state))
		return parts_default_text_style();
	struct parts_state *st = &parts->states[state];
	return st->type == PARTS_TEXT ? &st->text.ts : parts_default_text_style();
}

bool PE_GetPartsFontType(int parts_no, int *type, int state)
{
	struct text_style *ts = peek_text_style(parts_try_get(parts_no), --state);
	if (type)
		*type = (int)ts->face;
	return true;
}

bool PE_GetPartsFontSize(int parts_no, int *size, int state)
{
	struct text_style *ts = peek_text_style(parts_try_get(parts_no), --state);
	if (size)
		*size = (int)(ts->size + 0.5f);
	return true;
}

bool PE_GetPartsFontColor(int parts_no, int *r, int *g, int *b, int state)
{
	struct text_style *ts = peek_text_style(parts_try_get(parts_no), --state);
	if (r) *r = ts->color.r;
	if (g) *g = ts->color.g;
	if (b) *b = ts->color.b;
	return true;
}

bool PE_GetPartsFontBoldWeight(int parts_no, float *weight, int state)
{
	struct text_style *ts = peek_text_style(parts_try_get(parts_no), --state);
	if (weight)
		*weight = ts->bold_width;
	return true;
}

bool PE_GetPartsFontEdgeColor(int parts_no, int *r, int *g, int *b, int state)
{
	struct text_style *ts = peek_text_style(parts_try_get(parts_no), --state);
	if (r) *r = ts->edge_color.r;
	if (g) *g = ts->edge_color.g;
	if (b) *b = ts->edge_color.b;
	return true;
}

bool PE_GetPartsFontEdgeWeight(int parts_no, float *weight, int state)
{
	struct text_style *ts = peek_text_style(parts_try_get(parts_no), --state);
	/* 四边在 setter 里被写成同一个值，读左上即可。 */
	if (weight)
		*weight = ts->edge_left;
	return true;
}
