// Native shop and SAVE contexts. Reads only: game handlers own every mutation.
#ifndef CTR_TOUCHSHOPS_READ_H
#define CTR_TOUCHSHOPS_READ_H
#ifdef ENABLE_WAD16
#include <limits.h>
#include <string.h>
#include "ctr_touchui_core.h"
#include "ctr_touch_ext.h"
#include "ctr_bottom_view.h"
#include "ctr_savepage.h"
#include "runner.h"
#include "instance.h"
#include "gml_array.h"
#include "vm.h"
#ifdef CTRPORT_SHOPCENTRE
#include "ctr_shopsplit.h"
#endif

#if defined(CTRPORT_SHOPCENTRE) && defined(__3DS__) && defined(__arm__)
#define TS_ORDER __attribute__((no_reorder))
#else
#define TS_ORDER
#endif
#ifndef TS_FN
#define TS_FN static __attribute__((noinline, flatten, section(".text_touchshops"))) TS_ORDER
#endif
#ifndef TS_RO
#define TS_RO __attribute__((section(".rodata_touchshops")))
#endif
extern Instance* To_only(Runner*, int32_t);
extern bool To_exists(Runner*, int32_t);
extern bool CtrScreens_onBottom;
enum { TS_MENU, TS_COORD, TS_SELLPOS, TS_SELLYES, TS_BUFFER, TS_HALT, TS_CON,
       TS_BRATTY, TS_CATTY, TS_VALUE, TS_INTERACT, TS_PAGE, TS_SAVECOORD, TS_LANG, TS_NV };
enum { TS_SHOP1, TS_SHOP2, TS_SHOP3, TS_SHOP4, TS_SHOP5, TS_SAVE, TS_BATTLE, TS_WRITER, TS_DIALOGUE, TS_NO };
static const char tsNames[] TS_RO =
    "menu\0menuc\0sellpos\0sellpos2\0buffer\0halt\0con\0brattywriter\0cattywriter\0value\0"
    "interact\0menuno\0menucoord\0language\0"
    "obj_shop1\0obj_shop2\0obj_shop3\0obj_shop4\0obj_shop5\0obj_overworldcontroller\0"
    "obj_battlecontroller\0OBJ_WRITER\0obj_dialoguer\0";
typedef struct {
    const DataWin* data;
    int32_t variable[TS_NV], object[TS_NO];
    uint32_t phase;
    bool named;
} TsReader;

TS_FN int Ts_cell(Instance* owner, int key, int index) {
    RValue* v = IntRValueHashMap_findSlot(&owner->selfVars, key);
    if (index >= 0) {
        if (!v || v->type != RVALUE_ARRAY || !v->array) return INT_MIN;
        v = GMLArray_slot(v->array, index);
    }
    if (!v) return INT_MIN;
    if (v->type == RVALUE_INT32 || v->type == RVALUE_BOOL) return v->int32;
    if (v->type == RVALUE_REAL && v->real > INT_MIN && v->real <= INT_MAX) {
        int n = (int) v->real;
        if ((double) n == v->real) return n;
    }
    return INT_MIN;
}

// Shop5's exact value-dependent arrow graph, including its asymmetric Exit.
TS_FN int Ts_sellNext(int from, int direction, unsigned occupied) {
    if (direction == 2) return from < 8 && (from & 1) ? from - 1 : from;
    if (direction == 3) return from < 8 && !(from & 1) && (occupied & (1u << (from + 1))) ? from + 1 : from;
    if (direction == 0) {
        if (from < 2) return from;
        if (from < 8) return from - 2;
        for (int i = 6; i >= 0; i -= 2) if (occupied & (1u << i)) return i;
        return 0;
    }
    if (from >= 6) return 8;
    if (occupied & (1u << (from + 2))) return from + 2;
    if ((from & 1) && (occupied & (1u << (from + 1)))) return from + 1;
    return 8;
}

// Every name in one pass over each table (Ts_scanVariables and Ts_scanObjects, at the end), with the answers of one
// full scan per name. A variable takes the first entry with exactly its name and its scope (SELF for the instance
// cells, GLOBAL from interact on); a negative varID, or a later entry's unequal one, stops that name. Equal duplicates
// are fine. An object takes its first index with exactly its name. A name stopped or never found leaves the reader
// unnamed; one never found stays -1. Ts_read resolves once per data file, when a shop is eligible or SAVE has an
// adopted page, and again only when the runner's data file changes.
// The two scans are not TS_ORDER: like the measured lab build (tsmap1447) they follow the reader's ordered functions.
#define TS_SCAN_FN static __attribute__((noinline, section(".text_touchshops")))
#define TS_SCAN_MAX 32
#define TS_SCAN_BUCKETS 64u
TS_SCAN_FN bool Ts_scanVariables(const Vari* vari, const char* names, const int32_t* want, int n, int32_t* ids);
TS_SCAN_FN bool Ts_scanObjects(const Objt* objt, const char* names, int n, int32_t* ids);
_Static_assert(TS_NV <= TS_SCAN_MAX && TS_NO <= TS_SCAN_MAX, "one mask bit per name");
TS_FN void Ts_resolve(TsReader* c, const DataWin* data) {
    int32_t want[TS_NV];
    const char* objectNames = tsNames;
    for (int k = 0; k < TS_NV; ++k, objectNames += strlen(objectNames) + 1)
        want[k] = k < TS_INTERACT ? INSTANCE_SELF : INSTANCE_GLOBAL;
    bool named = Ts_scanVariables(&data->vari, tsNames, want, TS_NV, c->variable);
    named &= Ts_scanObjects(&data->objt, objectNames, TS_NO, c->object);
    c->named = named;
    c->data = data;
}


// Only the shop's own two named writers can jointly finish a shop3 line.
TS_FN int Ts_text(Runner* r, TsReader* c, Instance* owner, int family) {
    Instance** list = r->instancesByObject[c->object[TS_WRITER]];
    int count = 0, typing = 0, owned = 0, cattyHalt = 0;
    int bratty = Ts_cell(owner, c->variable[TS_BRATTY], -1);
    int catty = Ts_cell(owner, c->variable[TS_CATTY], -1);
    for (ptrdiff_t i = 0; i < arrlen(list); ++i) {
        Instance* w = list[i];
        if (!w->active || w->destroyed) continue;
        int halt = Ts_cell(w, c->variable[TS_HALT], -1);
        if (!w->visible || halt < 0 || ++count > 2) return 0;
        if (family == TS_SHOP3) {
            int bit = bratty >= 0 && w->instanceId == (uint32_t) bratty ? 1
                : catty >= 0 && w->instanceId == (uint32_t) catty ? 2 : 0;
            if (!bit || (owned & bit)) return 0;
            owned |= bit;
            if (bit == 2) cattyHalt = halt;
        }
        typing |= halt == 0;
    }
    if (!count || (family != TS_SHOP3 && count != 1)) return 0;
    // Both writers must finish. Native con=900 additionally waits for Catty's
    // halt=6; con=4/998/999 and the normal conversation keep their native Z.
    if (count == 2 && !typing) {
        int con = Ts_cell(owner, c->variable[TS_CON], -1);
        if (owned != 3 || con < 0 || (con == 900 && cattyHalt != 6)) return 0;
    }
    return typing ? TOUCH_KEY_X : TOUCH_KEY_Z;
}

// The native hit rectangles use view 0, including when the page is replayed at a different Bottom origin.
static __attribute__((noinline)) GMLCamera* Ts_camera(Runner* r) {
    GMLCamera* camera = Runner_getCameraForView(r, 0);
    if (!camera || camera->viewWidth != 320 || camera->viewHeight != 240
        || !(camera->viewX >= -32768 && camera->viewX <= 32400)
        || !(camera->viewY >= -32768 && camera->viewY <= 32500)) return NULL;
    return camera;
}

static __attribute__((noinline))
bool Ts_save(Runner* r, TsReader* c, TuMenu* m, CtrBottomView* view, const CtrSavePage* save,
             const Instance* owner, bool ja) {
    if (save->owner != owner->instanceId || save->japanese != ja || To_exists(r, c->object[TS_WRITER])) return false;
    int cursor = Ts_cell(r->vmContext->globalScopeInstance, c->variable[TS_SAVECOORD], 4);
    bool result = save->phase == CTR_SAVEPAGE_RESULT;
    if (cursor != save->cursor || (result ? cursor != 2 : save->phase != CTR_SAVEPAGE_CHOICES || (unsigned) cursor > 1))
        return false;
    GMLCamera* camera = Ts_camera(r);
    if (!camera) return false;
    *view = save->view;
    c->phase = TS_SAVE * 8 + 7 + ja * 64 + result * 128;
    if (result) {
        *m = (TuMenu) {.id = owner->instanceId, .ctx = TU_TEXT, .cursor = 2, .textKey = TOUCH_KEY_Z};
    } else {
        // Use view-local pixels so a fractional camera origin cannot shift a hit edge by one row or column.
        view->roomX0 -= camera->viewX;
        view->roomY0 -= camera->viewY;
        *m = (TuMenu) {.id = owner->instanceId, .ctx = TU_CHOICE, .count = 2, .cursor = (int8_t) cursor};
        memset(m->next, -1, sizeof(m->next));
        // Native labels draw at view row 120 (saveNoteLabel); their ink ends at row 132 in both fonts.
        // A fresh tap below the ink is background, and even the held-stroke margin ends before the border at 143.
        for (int i = 0; i < 2; ++i) {
            int col = ja ? 92 + 95 * i : 85 + 90 * i;
            m->item[i] = (TouchRect) {col - 12, 113, col + 78, 133};
            m->next[i][2] = m->next[i][3] = (int8_t) (1 - i);
        }
    }
    return true;
}

// Whole shops use the game picture, or the centred shop's adopted page. This lease never maps SAVE.
static __attribute__((noinline)) bool Ts_shopView(Runner* r, CtrBottomView* view, int* drawnPage) {
    GMLCamera* camera = Ts_camera(r);
    if (!camera) return false;
#ifdef CTRPORT_SHOPCENTRE
    if (CtrShopmove_topLease && CtrShopCentre_touchView(r, view, drawnPage)) return true;
#else
    (void) drawnPage;
#endif
    return CtrScreens_onBottom && CtrLayout_bottomView(r, view) && view->roomX0 == camera->viewX
        && view->roomY0 == camera->viewY && view->roomPerPx == 1;
}

TS_FN bool Ts_read(Runner* r, TsReader* c, TuMenu* m, CtrBottomView* view, CtrSavePage* save) {
    if (!r || !r->dataWin || !r->instancesByObject || !r->vmContext || !r->vmContext->globalScopeInstance
        || !r->viewsEnabled || !r->views[0].enabled) return false;
    bool shops = CtrScreens_onBottom;
#ifdef CTRPORT_SHOPCENTRE
    shops |= CtrShopmove_topLease;
#endif
    bool saveShown = CtrSavePage_adopted(r, save);
    if (!shops && !saveShown) return false;
    if (c->data != r->dataWin) Ts_resolve(c, r->dataWin);
    if (!c->named || To_exists(r, c->object[TS_BATTLE]) || To_exists(r, c->object[TS_DIALOGUE])) return false;
    Instance* global = r->vmContext->globalScopeInstance;
    Instance* owner = NULL;
    int family = -1;
    for (int i = 0; i <= TS_SAVE; ++i) {
        if (i == TS_SAVE && (family >= 0 || !saveShown || Ts_cell(global, c->variable[TS_INTERACT], -1) != 5
                            || Ts_cell(global, c->variable[TS_PAGE], -1) != 4)) continue;
        if (!To_exists(r, c->object[i])) continue;
        Instance* candidate = To_only(r, c->object[i]);
        if (!candidate || !candidate->visible) return false;
        // The overworld controller may survive behind a whole shop.
        if (owner) return false;
        owner = candidate; family = i;
    }
    if (!owner) return false;
    RValue* language = IntRValueHashMap_findSlot(&global->selfVars, c->variable[TS_LANG]);
    if (!language || language->type != RVALUE_STRING || !language->string) return false;
    bool ja = language->string[0] == 'j' && language->string[1] == 'a' && !language->string[2];
    if (family == TS_SAVE) return Ts_save(r, c, m, view, save, owner, ja);
    save->actionToken = 0;
    int drawnPage = INT_MIN;
    if (!shops || !Ts_shopView(r, view, &drawnPage)) return false;
    int page = Ts_cell(owner, c->variable[TS_MENU], -1);
    if (page < 0 || page > 6 || (page > 4 && family != TS_SHOP5)) return false;
#ifdef CTRPORT_SHOPCENTRE
    bool centred = drawnPage != INT_MIN;
    if (centred && page != drawnPage) return false;
#endif
    int cursor = Ts_cell(owner, c->variable[page == 5 ? TS_SELLPOS : page == 6 ? TS_SELLYES : TS_COORD], page < 5 ? page : -1);
    *m = (TuMenu) {.id = owner->instanceId, .ctx = TU_CHOICE,
        .count = page == 0 ? 4 : page == 1 || page == 3 ? 5 : page == 5 ? 9 : 2, .cursor = (int8_t) cursor};
    memset(m->next, -1, sizeof(m->next));
    unsigned occupied = 0;
    if (page == 5) for (int i = 0; i < 8; ++i) {
        int value = Ts_cell(owner, c->variable[TS_VALUE], i);
        if (value == INT_MIN) return false;
        if (value != 0) occupied |= 1u << i;
    }
    c->phase = (uint32_t) (page + family * 8 + ja * 64) | (occupied << 8);
    if (page == 4) {
        m->ctx = TU_TEXT;
        m->box = (TouchRect) {0, 100, 320, 240};
#ifdef CTRPORT_SHOPCENTRE
        if (centred) m->box.y0 = CTR_SHOPSPLIT_BAND;
#endif
        m->textKey = (uint32_t) Ts_text(r, c, owner, family);
        return m->textKey != 0;
    }
    if (cursor < 0 || cursor >= m->count || (page == 5 && cursor < 8 && !(occupied & (1u << cursor)))
        || (page == 6 && (Ts_cell(owner, c->variable[TS_BUFFER], -1) == INT_MIN
                         || Ts_cell(owner, c->variable[TS_BUFFER], -1) > 0))) return false;
    for (int i = 0; i < m->count; ++i) {
        int x = page == 0 || page == 2 ? (ja ? 250 : 240) : 30;
        int y = page == 2 ? 170 + 15 * i : 130 + 20 * i;
        int width = page == 0 || page == 2 ? 64 : 270;
        if (page == 5) { x = (ja ? 25 : 30) + (i & 1) * (ja ? 151 : 140); y = i == 8 ? 210 : 130 + 20 * (i / 2); width = 125; }
        if (page == 6) { x = 80 + 110 * i; y = ja ? 186 : 180; width = 78; }
        if (page != 5 || i == 8 || (occupied & (1u << i))) m->item[i] = (TouchRect) {x - 12, y - 3, x + width, y + (page == 2 ? 11 : 16)};
        if (page >= 6) m->next[i][2] = m->next[i][3] = (int8_t) (1 - i);
        else if (page == 5) for (int d = 0; d < 4; ++d) m->next[i][d] = (int8_t) Ts_sellNext(i, d, occupied);
        else { m->next[i][0] = (int8_t) ((i + m->count - 1) % m->count); m->next[i][1] = (int8_t) ((i + 1) % m->count); }
    }
    return true;
}

// Main page (menu 0): the shopkeeper's greeting is typed into the divided box's left panel
// (divider 210, or 220 in Japanese), and each shop's Draw skips it on X while a writer
// types. Only a fresh pen-down on that typing text, with no physical key, takes it; the stroke then stays
// dead until lift. A finished greeting has no key there (Z would pick a row).
// Page, family and language are the phase Ts_read just published.
TS_FN bool Ts_greeting(Runner* r, TsReader* c, TuState* s, const CtrTouchExtIn* in, int x, int y) {
    uint32_t phase = c->phase;
    int family = (int) (phase >> 3 & 7);
    if ((phase & 7) != 0 || !in->pen || s->pen || s->mode != TU_IDLE || ((in->pressed | in->held) & TOUCH_KEY_ABANDON)
        || !Touch_inside((TouchRect) {4, 124, phase & 64 ? 220 : 210, 237}, x, y, 0)) return false;
    Instance* owner = To_only(r, c->object[family]);
    if (!owner || Ts_text(r, c, owner, family) != TOUCH_KEY_X) return false;
    Tu_reset(s, true);
    return true;
}

// Ts_resolve's one pass. A 64-bucket mask table on the stack, keyed by each listed name's 32-bit FNV-1a hash, says
// which names an entry can be; strcmp, which decides every match, runs only when the whole hash agrees. A first-bytes
// key would not do: the object names share one prefix. A variable whose scope no live name wants is passed over without
// reading its name. No allocation; nothing is kept.
static inline __attribute__((always_inline)) uint32_t Ts_scanHash(const char* s) {
    uint32_t h = 2166136261u;
    while (*s) h = (h ^ (uint8_t) *s++) * 16777619u;
    return h;
}

// names: n NUL-terminated names back to back; at[k] and hash[k] get each one's start and hash, bucket the masks.
static inline __attribute__((always_inline)) void Ts_scanIndex(const char* names, int n, const char** at, uint32_t* hash,
                                                               uint32_t* bucket) {
    memset(bucket, 0, TS_SCAN_BUCKETS * sizeof(*bucket));
    for (int k = 0; k < n; ++k, names += strlen(names) + 1) {
        at[k] = names;
        hash[k] = Ts_scanHash(names);
        bucket[hash[k] & (TS_SCAN_BUCKETS - 1u)] |= 1u << k;
    }
}

// want[k]: name k's instanceType; ids[n] receives the varIDs.
TS_SCAN_FN bool Ts_scanVariables(const Vari* vari, const char* names, const int32_t* want, int n, int32_t* ids) {
    const char* at[TS_SCAN_MAX];
    uint32_t hash[TS_SCAN_MAX], bucket[TS_SCAN_BUCKETS], typeMask[TS_SCAN_MAX];
    int32_t types[TS_SCAN_MAX];
    int typeCount = 0;
    bool named = true;
    Ts_scanIndex(names, n, at, hash, bucket);
    for (int k = 0; k < n; ++k) {
        ids[k] = -1;
        int t = 0;
        while (t < typeCount && types[t] != want[k]) ++t;
        if (t == typeCount) types[typeCount] = want[k], typeMask[typeCount++] = 0;
        typeMask[t] |= 1u << k;
    }
    uint32_t live = n == 32 ? ~0u : (1u << n) - 1u;
    const Variable* v = vari->variables;
    for (uint32_t i = 0; i < vari->variableCount && live; ++i, ++v) {
        uint32_t cand = 0;
        for (int t = 0; t < typeCount; ++t)
            if (v->instanceType == types[t]) { cand = typeMask[t] & live; break; }
        if (!cand || !v->name) continue;
        uint32_t h = Ts_scanHash(v->name);
        cand &= bucket[h & (TS_SCAN_BUCKETS - 1u)];
        while (cand) {
            int k = __builtin_ctz(cand);
            cand &= cand - 1u;
            if (hash[k] != h || strcmp(v->name, at[k])) continue;
            if (v->varID < 0 || (ids[k] >= 0 && ids[k] != v->varID)) { named = false; live &= ~(1u << k); continue; }
            ids[k] = v->varID;
        }
    }
    for (int k = 0; k < n; ++k) if (ids[k] < 0) named = false;
    return named;
}

// ids[n] receives the object indices.
TS_SCAN_FN bool Ts_scanObjects(const Objt* objt, const char* names, int n, int32_t* ids) {
    const char* at[TS_SCAN_MAX];
    uint32_t hash[TS_SCAN_MAX], bucket[TS_SCAN_BUCKETS];
    Ts_scanIndex(names, n, at, hash, bucket);
    for (int k = 0; k < n; ++k) ids[k] = -1;
    uint32_t left = n == 32 ? ~0u : (1u << n) - 1u;
    for (uint32_t i = 0; i < objt->count && left; ++i) {
        const char* name = objt->objects[i].name;
        if (!name) continue;
        uint32_t h = Ts_scanHash(name);
        uint32_t cand = left & bucket[h & (TS_SCAN_BUCKETS - 1u)];
        while (cand) {
            int k = __builtin_ctz(cand);
            cand &= cand - 1u;
            if (hash[k] == h && !strcmp(name, at[k])) ids[k] = (int32_t) i, left &= ~(1u << k);
        }
    }
    return !left;
}
#endif
#endif
