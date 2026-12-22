// Split Omega: retain only the white sprites that a normal boss's own Step retires.
// No instance or VM reference survives capture. Stock destroys the boss and all its children.
#define GW_CODE __attribute__((noinline, optimize("Os"), section(".text_m0b")))
// Bulletmaster Step's soul_rescue==1 volley spawns eight spec-0 bosses and one spec-1 ACT carrier.
// The parts' User 4 (the ACT's conversion) sets only sprite_index to the thumbs-up and image_blend to 65280.
enum { GW_WHEELS = 8, GW_MEMBERS = 7, GW_ACT_SLOT = 4, GW_DEPTH = -30, GW_HEAL_BLEND = 0x00FF00 };
enum { GW_SPEC, GW_COUNT, GW_IDS, GW_ANGLES, GW_TURN, GW_RADIUS, GW_TIMER, GW_SLOW, GW_CON, GW_VARS };

typedef struct {
    uint32_t id;
    int32_t order;
    GMLReal angle; // the parent's unwrapped gloveang[i], before adding ourang
    float x, y, rotation, xs, ys, alpha;
    uint32_t blend;
} M0bGloveMember;

typedef struct {
    int32_t item;
    GMLReal turn, radius, timer;
    float x, y, speed, vspeed, extent;
    bool slow, advanced;
    M0bGloveMember member[GW_MEMBERS];
} M0bGloveWheel;

static struct {
    int32_t boss, part, act; // object index + 1 (m0bOmegaFxObject)
    int32_t var[GW_VARS], rescue, heal; // heal: the green sprite's index
    float ox, oy;
    bool green;                  // the copies follow the native conversion; set once per lifetime
    uint32_t carrier, actId;     // the wave captured at the first retirement
    int32_t carrierKey;
    unsigned live, pending, visible; // slot bits; pending must prove the native children went away
    uint8_t count, next, order[GW_WHEELS * GW_MEMBERS]; // flattened member indices in native draw order
    M0bGloveWheel wheel[GW_WHEELS];
} m0bGlove;

// The native room/wave ends the lifetime, not a renderer interval: retry can readmit the same fight.
static GW_CODE void m0bGloveReset(const M0b* m) {
    m0bGlove.live = m0bGlove.pending = 0;
    m0bGlove.count = 0;
    m0bGlove.green = false;
    m0bGloveDue = false;
    if (m0bGloveWatch) {
        m0bGloveWatch = false;
        m0bHooks(m);
    }
}

static GW_CODE bool m0bGloveBind(const Runner* r) {
    if (m0bGlove.boss == 0) {
        m0bGlove.boss = m0bOmegaFxObject(r->dataWin, "obj_6glove_boss");
        m0bGlove.part = m0bOmegaFxObject(r->dataWin, "obj_6glove_part");
        m0bGlove.act = m0bOmegaFxObject(r->dataWin, "obj_6glove_act");
        const char* const vars[GW_VARS] = {"spec", "maxnum", "glove", "gloveang", "ourang", "radius", "siner", "slower", "con"};
        for (unsigned i = 0; i < GW_VARS; ++i) {
            ptrdiff_t slot = shgeti(r->vmContext->varNameMap, (char*) vars[i]);
            if (slot < 0) {
                m0bGlove.boss = -1;
                return false;
            }
            m0bGlove.var[i] = r->vmContext->varNameMap[slot].value;
        }
        m0bGlove.rescue = -1;
        const Variable* v = r->dataWin->vari.variables;
        for (uint32_t i = 0; i < r->dataWin->vari.variableCount; ++i) {
            if (v[i].instanceType == INSTANCE_GLOBAL && strcmp(v[i].name, "soul_rescue") == 0) {
                m0bGlove.rescue = v[i].varID;
                break;
            }
        }
        m0bGlove.heal = -1;
        const Sprite* s = r->dataWin->sprt.sprites;
        for (uint32_t i = 0; i < r->dataWin->sprt.count; ++i) {
            if (s[i].name != nullptr && strcmp(s[i].name, "spr_6glove_thumbsup") == 0) {
                m0bGlove.heal = (int32_t) i;
                break;
            }
        }
    }
    return m0bGlove.boss > 0 && m0bGlove.part > 0 && m0bGlove.act > 0 && m0bGlove.rescue >= 0 && m0bGlove.heal >= 0;
}

static inline RValue m0bGloveVar(const Instance* i, unsigned k) {
    return IntRValueHashMap_get(&i->selfVars, m0bGlove.var[k]);
}

static inline const Instance* m0bGloveInstance(const Runner* r, int key) {
    __typeof__(*r->instancesById)* byId = r->instancesById;
    if (byId == nullptr) return nullptr;
    ptrdiff_t at;
    return hmget_ts(byId, key, at);
}

static inline bool m0bGloveInWave(const Runner* r) {
    const Instance* global = r->vmContext->globalScopeInstance;
    return r->currentRoomIndex == 294 && r->pendingRoom == -1 && global != nullptr &&
           RValue_toReal(IntRValueHashMap_get(&global->selfVars, m0bGlove.rescue)) == 1;
}

// Only the ACT in the captured carrier's slot can convert the copies. Alarm 4 leaves 3.1 pending:
// depth -30 still draws white on that pass, before the depth -31 ACT Draw does User 4 and leaves 3.
static GW_CODE bool m0bGloveSettled(const Runner* r, uint32_t actId) {
    Instance** acts = r->instancesByExactObject[m0bGlove.act - 1];
    for (size_t i = 0; i < arrlenu(acts); ++i) {
        const Instance* a = acts[i];
        if (a->instanceId == actId && a->active && !a->destroyed)
            return RValue_toReal(m0bGloveVar(a, GW_CON)) == 3;
    }
    return false;
}

// The spec-1 boss replaces slot 4 with the ACT in its User 6. Bind at retirement, not at
// conversion: an ACT or boss encountered later must not take ownership of an earlier copy.
static GW_CODE const Instance* m0bGloveFindCarrier(const Runner* r, uint32_t* actId) {
    Instance** bosses = r->instancesByExactObject[m0bGlove.boss - 1];
    for (size_t i = 0; i < arrlenu(bosses); ++i) {
        const Instance* b = bosses[i];
        if (!b->active || b->destroyed || RValue_toReal(m0bGloveVar(b, GW_SPEC)) != 1) continue;
        RValue ids = m0bGloveVar(b, GW_IDS);
        const Instance* a = m0bGloveInstance(r, (int32_t) RValue_toReal(GMLArray_getOnArrayRef(&ids, GW_ACT_SLOT)));
        if (a != nullptr && a->objectIndex == m0bGlove.act - 1 && a->active && !a->destroyed) {
            *actId = a->instanceId;
            return b;
        }
    }
    return nullptr;
}

static inline const Instance* m0bGloveCarrier(const Runner* r) {
    const Instance* c = m0bGloveInstance(r, (int) m0bGlove.carrier);
    return c != nullptr && c->active && !c->destroyed && c->objectIndex == m0bGlove.boss - 1 &&
           UTORDER_KEY(c) == m0bGlove.carrierKey ? c : nullptr;
}

// Bound the whole rotated frame, not just the stored/trimmed texture item.
static inline float m0bGloveExtent(const Sprite* s, float xs, float ys) {
    return fmaxf(fabsf((float) s->originX), fabsf((float) s->width - s->originX)) * fabsf(xs) +
           fmaxf(fabsf((float) s->originY), fabsf((float) s->height - s->originY)) * fabsf(ys);
}

static GW_CODE bool m0bGloveConvert(const Runner* r) {
    const Sprite* s = &r->dataWin->sprt.sprites[m0bGlove.heal];
    int32_t item = Renderer_resolveTPAGIndex(r->dataWin, m0bGlove.heal, 0);
    if (s->nineSliceEnabled || s->textureCount != 1 || item < 0) return false;
    m0bGlove.ox = (float) s->originX;
    m0bGlove.oy = (float) s->originY;
    unsigned bits = m0bGlove.live;
    while (bits != 0) {
        M0bGloveWheel* w = &m0bGlove.wheel[__builtin_ctz(bits)];
        w->item = item;
        w->extent = 0;
        for (unsigned k = 0; k < GW_MEMBERS; ++k) {
            w->member[k].blend = GW_HEAL_BLEND;
            w->extent = fmaxf(w->extent, m0bGloveExtent(s, w->member[k].xs, w->member[k].ys));
        }
        bits &= bits - 1;
    }
    m0bGlove.green = true;
    return true;
}

// White admits retirements only at soul_rescue==1. The converting ACT's next Draw sets 2;
// the green copies end with their carrier boss, not the ACT, the global, or any collectible part.
static GW_CODE const Instance* m0bGloveLife(const Runner* r) {
    if (r->currentRoomIndex != 294 || r->pendingRoom != -1) return nullptr;
    const Instance* carrier = m0bGloveCarrier(r);
    if (carrier == nullptr || m0bGlove.green) return carrier;
    if (m0bGloveSettled(r, m0bGlove.actId)) return m0bGloveConvert(r) ? carrier : nullptr;
    return m0bGloveInWave(r) ? carrier : nullptr;
}

static GW_CODE bool m0bGloveCapture(M0bGloveWheel* w, const Runner* r, const Instance* owner) {
    if (RValue_toReal(m0bGloveVar(owner, GW_COUNT)) != GW_MEMBERS || owner->hspeed != 0.0f ||
        (owner->speed != 0.0f && owner->direction != 270.0f)) return false;
    RValue ids = m0bGloveVar(owner, GW_IDS), angles = m0bGloveVar(owner, GW_ANGLES);
    if (ids.type != RVALUE_ARRAY || angles.type != RVALUE_ARRAY ||
        GMLArray_length1D(ids.array) != GW_MEMBERS || GMLArray_length1D(angles.array) != GW_MEMBERS) return false;
    const int32_t white = r->dataWin->objt.objects[m0bGlove.part - 1].spriteId;
    if ((uint32_t) white >= r->dataWin->sprt.count) return false;
    const Sprite* s = &r->dataWin->sprt.sprites[white];
    // Stock white is single-frame and every child uses the ordinary sprite entry.
    if (s->nineSliceEnabled || s->textureCount != 1) return false;
    int32_t item = Renderer_resolveTPAGIndex(r->dataWin, white, 0);
    if (item < 0) return false;
    w->extent = 0;
    for (unsigned k = 0; k < GW_MEMBERS; ++k) {
        int32_t id = (int32_t) RValue_toReal(GMLArray_getOnArrayRef(&ids, k));
        const Instance* p = m0bGloveInstance(r, id);
        if (p == nullptr || !p->active || p->destroyed || !p->visible || p->objectIndex != m0bGlove.part - 1 ||
            p->spriteIndex != white || p->depth != GW_DEPTH) return false;
        w->member[k] = (M0bGloveMember) {
            p->instanceId, UTORDER_KEY(p), RValue_toReal(GMLArray_getOnArrayRef(&angles, k)),
            p->x, p->y, (float) p->imageAngle, p->imageXscale, p->imageYscale, p->imageAlpha, p->imageBlend
        };
        w->extent = fmaxf(w->extent, m0bGloveExtent(s, p->imageXscale, p->imageYscale));
    }
    m0bGlove.ox = (float) s->originX;
    m0bGlove.oy = (float) s->originY;
    w->item = item;
    w->x = owner->x;
    w->y = owner->y;
    w->turn = RValue_toReal(m0bGloveVar(owner, GW_TURN));
    w->radius = RValue_toReal(m0bGloveVar(owner, GW_RADIUS));
    w->timer = RValue_toReal(m0bGloveVar(owner, GW_TIMER));
    w->slow = RValue_toReal(m0bGloveVar(owner, GW_SLOW)) == 1;
    w->speed = owner->speed;
    w->vspeed = owner->vspeed;
    w->advanced = false;
    return true;
}

static GW_CODE void m0bGloveDestroyed(const Runner* r, const Instance* owner) {
    if (owner->objectIndex != m0bGlove.boss - 1 || !owner->active || !owner->destroyed || !(owner->y > 1000)) return;
    // The runner calls after setting destroyed, before the owner's Destroy walks its seven children.
    // Only the owner's own normal Step's spec-0 retirement belongs to this visual.
    const VMContext* vm = r->vmContext;
    if (vm->currentInstance != owner || m0bEventSelf(vm) != owner || vm->currentEventType != EVENT_STEP ||
        vm->currentEventSubtype != STEP_NORMAL || vm->currentEventObjectIndex != owner->objectIndex ||
        RValue_toReal(m0bGloveVar(owner, GW_SPEC)) != 0 || !m0bGloveInWave(r) || m0bGlove.green) return;
    unsigned free = ((1u << GW_WHEELS) - 1u) & ~m0bGlove.live;
    if (free == 0) return;
    uint32_t actId = m0bGlove.actId;
    const Instance* carrier = m0bGlove.live != 0 ? m0bGloveCarrier(r) : m0bGloveFindCarrier(r, &actId);
    if (carrier == nullptr || m0bGloveSettled(r, actId)) return;
    unsigned slot = (unsigned) __builtin_ctz(free);
    if (!m0bGloveCapture(&m0bGlove.wheel[slot], r, owner)) return;
    m0bGlove.carrier = carrier->instanceId;
    m0bGlove.carrierKey = UTORDER_KEY(carrier);
    m0bGlove.actId = actId;
    m0bGlove.live |= 1u << slot;
    m0bGlove.pending |= 1u << slot;
}

// Inherit the previous Step's post-pose float motion first. The current orbit uses the old siner;
// the current decrement is for the following Step's motion. Do not truncate a tiny negative remainder early.
static inline void m0bGloveTick(M0bGloveWheel* w, bool braking) {
    w->y += w->vspeed;
    GMLReal n = w->timer++;
    GMLReal angular = (GMLReal) 1.1 + (GMLReal) 0.5 * GMLReal_sin(n / 6);
    w->radius += 3 * GMLReal_sin(n / 12);
    for (unsigned k = 0; k < GW_MEMBERS; ++k) w->member[k].angle += angular;
    w->advanced = true;
    w->slow |= braking;
    if (w->slow) {
        w->speed = w->speed > 0.0f ? (float) ((GMLReal) w->speed - (GMLReal) 0.05) : 0.0f;
        float v = w->speed, rounded = roundf(v);
        w->vspeed = fabsf(v - rounded) < 1e-4f ? rounded : v;
    }
}

static void m0bGloveResolvePending(const Runner* r);

static GW_CODE void m0bGloveStep(const M0b* m, const Runner* r) {
    // Also validate children before the next native Step if this retirement's Draw was refused.
    if (m0bGlove.pending != 0) m0bGloveResolvePending(r);
    if (m0bGlove.live == 0) {
        if (!m0bGloveInWave(r)) m0bGloveReset(m);
        return;
    }
    const Instance* carrier = m0bGloveLife(r);
    if (carrier == nullptr) {
        m0bGloveReset(m);
        return;
    }
    // The ACT can be touched without running its Draw. Read the native boss flag written by
    // User 5, not the ACT's con/visibility. The retained wheel advances once per real Step.
    bool braking = RValue_toReal(m0bGloveVar(carrier, GW_SLOW)) == 1;
    unsigned bits = m0bGlove.live;
    while (bits != 0) {
        m0bGloveTick(&m0bGlove.wheel[__builtin_ctz(bits)], braking);
        bits &= bits - 1;
    }
}

static inline const M0bGloveMember* m0bGloveMember(unsigned index) {
    return &m0bGlove.wheel[index / GW_MEMBERS].member[index % GW_MEMBERS];
}

static GW_CODE void m0bGloveResolvePending(const Runner* r) {
    unsigned bits = m0bGlove.pending;
    while (bits != 0) {
        unsigned slot = (unsigned) __builtin_ctz(bits);
        for (unsigned k = 0; k < GW_MEMBERS; ++k) {
            const Instance* p = m0bGloveInstance(r, m0bGlove.wheel[slot].member[k].id);
            if (p != nullptr && !p->destroyed) {
                m0bGlove.live &= ~(1u << slot); // stock still owns the picture; do not duplicate it later either
                break;
            }
        }
        bits &= bits - 1;
    }
    // Sort only at a retirement, not per Draw. The release's descending creation counter is not instanceId.
    m0bGlove.count = 0;
    bits = m0bGlove.live;
    while (bits != 0) {
        unsigned first = (unsigned) __builtin_ctz(bits) * GW_MEMBERS;
        for (unsigned k = first; k < first + GW_MEMBERS; ++k) {
            unsigned at = m0bGlove.count++;
            while (at != 0 && m0bGloveMember(m0bGlove.order[at - 1])->order > m0bGloveMember(k)->order) {
                m0bGlove.order[at] = m0bGlove.order[at - 1];
                --at;
            }
            m0bGlove.order[at] = (uint8_t) k;
        }
        bits &= bits - 1;
    }
    m0bGlove.pending = 0;
}

static GW_CODE bool m0bGloveView(const ComposeFrame* f, int32_t item, float* topEdge, float* bottomEdge) {
    // A contextless sprite must resolve to exactly the live part's fixed view. The conservative bounds
    // below prove no Top/death-read contributor, and avoid submissions for wheels already below Bottom.
    ComposeSite site = {.object = COMPOSE_NO_OBJECT, .event = COMPOSE_EVENT_OTHER, .call = COMPOSE_CALL_SPRITE, .asset = item};
    uint32_t flags;
    uint32_t place = Compose_specPlace(f, &site, nullptr, &flags);
    if (!(flags & COMPOSE_PLACE_DEFAULT) || place >= f->placementCount) return false;
    site.object = m0bGlove.part - 1;
    site.event = COMPOSE_EVENT_DRAW;
    if (Compose_specPlace(f, &site, nullptr, &flags) != place || (flags & COMPOSE_PLACE_DEFAULT)) return false;
    const ComposePlacement* p = &f->placements[place];
    if (p->count != 2) return false;
    unsigned panels = 0;
    for (unsigned i = 0; i < p->count; ++i) {
        const ComposePiece* c = &f->pieces[p->first + i];
        // Unbounded table pieces leave the actual geometry/scissor to the sprite entry.
        if (c->op != COMPOSE_OP_TRANSLATE || (c->flags & ~COMPOSE_PIECE_UNCULLED) || c->alpha != 255 || c->panel > COMPOSE_PANEL_BOTTOM)
            return false;
        panels |= 1u << c->panel;
        float edge = f->viewY + ((float) c->clipRect.y1 - c->dy) * f->cy;
        if (c->panel == COMPOSE_PANEL_TOP) *topEdge = edge;
        else *bottomEdge = edge;
    }
    return panels == ((1u << COMPOSE_PANEL_TOP) | (1u << COMPOSE_PANEL_BOTTOM));
}

static inline void m0bGloveNext(void) {
    while (m0bGlove.next < m0bGlove.count && !(m0bGlove.visible & (1u << (m0bGlove.order[m0bGlove.next] / GW_MEMBERS))))
        ++m0bGlove.next;
    m0bGloveDue = m0bGlove.next < m0bGlove.count;
}

static GW_CODE void m0bGloveFrame(const M0b* m, const Runner* r) {
    m0bGloveDue = false;
    if (m->battle.group != 307 || !m0bGloveBind(r)) return;
    if (m0bGlove.pending != 0) m0bGloveResolvePending(r);
    if (m0bGlove.live != 0 ? m0bGloveLife(r) == nullptr : !m0bGloveInWave(r)) {
        m0bGloveReset(m);
        return;
    }
    if (!m0bGloveWatch) {
        m0bGloveWatch = true;
        m0bHooks(m);
    }
    if (m0bGlove.count == 0) return;
    float top, bottom;
    if (!m0bGloveView(&m->frame, m0bGlove.wheel[m0bGlove.order[0] / GW_MEMBERS].item, &top, &bottom)) return;
    m0bGlove.visible = 0;
    unsigned bits = m0bGlove.live;
    while (bits != 0) {
        unsigned slot = (unsigned) __builtin_ctz(bits);
        const M0bGloveWheel* w = &m0bGlove.wheel[slot];
        double first = w->y - GMLReal_fabs(w->radius) - w->extent;
        if (first > top && first < bottom) m0bGlove.visible |= 1u << slot;
        bits &= bits - 1;
    }
    m0bGlove.next = 0;
    m0bGloveNext();
    CtrM0b_lingerDue |= m0bGloveDue;
}

// Compare the next visible copy, not just the wheel's depth. At equal depth tiles are first, then
// instances (ascending native draw key), then the remaining drawable types in this legacy room.
static inline bool m0bGloveFirst(const Drawable* d) {
    return d->depth < GW_DEPTH || (d->depth == GW_DEPTH && d->type != DRAWABLE_TILE &&
           (d->type != DRAWABLE_INSTANCE || m0bGloveMember(m0bGlove.order[m0bGlove.next])->order < d->order));
}

static GW_CODE void m0bGloveAt(const M0b* m, Runner* r, int32_t next) {
    const Drawable* d = next < 0 ? nullptr : &r->cachedDrawables[next - 1];
    if (d != nullptr && !m0bGloveFirst(d)) return;
    Renderer* renderer = r->renderer;
    const float* world = renderer->gmlMatrices[MATRIX_WORLD].m;
    if (m->refused || m->ofx.fell || r->pendingRoom != -1 || !CtrRenderer_bsAppBound(renderer) || world[0] != 1.0f || world[5] != 1.0f ||
        world[1] != 0.0f || world[4] != 0.0f || world[12] != 0.0f || world[13] != 0.0f) {
        m0bGloveDue = false; // refuse this pass, not the stock lifetime or its clock
        return;
    }
    if (r->viewCurrent != 0 || !r->drawEnabled || renderer->drawMuted || (r->drawSkip.active && r->drawSkip.skipSelf)) return;
    VMContext* vm = r->vmContext;
    Instance* was = vm->currentInstance;
    int32_t event = vm->currentEventType, savedDepth = r->drawDepth;
    vm->currentInstance = nullptr;
    vm->currentEventType = -1;
    r->drawDepth = GW_DEPTH;
    do {
        unsigned index = m0bGlove.order[m0bGlove.next];
        const M0bGloveWheel* w = &m0bGlove.wheel[index / GW_MEMBERS];
        const M0bGloveMember* p = m0bGloveMember(index);
        float x = p->x, y = p->y, rotation = p->rotation;
        if (w->advanced) {
            GMLReal angle = p->angle + w->turn, rad = angle * (M_PI / 180.0);
            GMLReal dx = w->radius * GMLReal_cos(rad), dy = -w->radius * GMLReal_sin(rad);
            x = (float) (w->x + (GMLReal_fabs(dx) < (GMLReal) 1e-4 ? 0 : dx));
            y = (float) (w->y + (GMLReal_fabs(dy) < (GMLReal) 1e-4 ? 0 : dy));
            rotation = (float) angle;
        }
        renderer->vtable->drawSprite(renderer, w->item, x, y, m0bGlove.ox, m0bGlove.oy, p->xs, p->ys, rotation, p->blend, p->alpha);
        if (!m0bGloveDue) break; // a camera fall inside the sprite entry
        ++m0bGlove.next;
        m0bGloveNext();
    } while (m0bGloveDue && (d == nullptr || m0bGloveFirst(d)));
    r->drawDepth = savedDepth;
    vm->currentInstance = was;
    vm->currentEventType = event;
}
#undef GW_CODE
