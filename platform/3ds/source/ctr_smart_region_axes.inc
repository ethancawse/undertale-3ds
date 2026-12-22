// Shared surface-pixel spans for Smart emission and the M0B ink query.
#ifdef M0B_CHECK_SMART_RANGE
    const C3D_Mtx* m = &r->projection;
#else
    const C3D_Mtx* m = CTR_SMART_VIEW(r);
#endif
    if (!r->gameProjection || m->r[0].y != 0.0f || m->r[1].x != 0.0f || m->r[3].x != 0.0f || m->r[3].y != 0.0f || m->r[3].w != 1.0f) return false;
    if (px[0] != px[3] || px[1] != px[2] || py[0] != py[1] || py[2] != py[3]) return false;
    // Surface pixel = k * drawing unit + o; the top of the image is NDC +1.
    float kx = m->r[0].x * 0.5f * (float) r->viewport.w, ky = -m->r[1].y * 0.5f * (float) r->viewport.h;
    float ox = (m->r[0].w + 1.0f) * 0.5f * (float) r->viewport.w + (float) r->viewport.x;
    float oy = (1.0f - m->r[1].w) * 0.5f * (float) r->viewport.h + (float) r->viewport.y;
    if (kx == 0.0f || ky == 0.0f) return false;
    // Corner 0 shows texel (sx0, sy0); left to right and top to bottom on
    // the surface, mirrored or not.
    float x0 = kx * px[0] + ox, x1 = kx * px[1] + ox, y0 = ky * py[0] + oy, y1 = ky * py[2] + oy;
    float tx0 = sx0, tx1 = sx1, ty0 = sy0, ty1 = sy1;
    if (x0 > x1) {
        float t = x0; x0 = x1; x1 = t;
        t = tx0; tx0 = tx1; tx1 = t;
    }
    if (y0 > y1) {
        float t = y0; y0 = y1; y1 = t;
        t = ty0; ty0 = ty1; ty1 = t;
    }
    if (fabsf((x1 - x0) - fabsf(tx1 - tx0)) > 0.01f || fabsf((y1 - y0) - fabsf(ty1 - ty0)) > 0.01f) return false;
#ifdef M0B_CHECK_SMART_RANGE
    if (!(x0 >= -16000.0f && x1 <= 16000.0f && y0 >= -16000.0f && y1 <= 16000.0f)) return -1;
#endif
    // At one texel a surface pixel the full-resolution surface shows each
    // texel at the pixel its centre falls in, rounded to whole pixels here.
    int32_t ax0 = (int32_t) floorf(x0 + 0.5f), ay0 = (int32_t) floorf(y0 + 0.5f);
    int32_t ax1 = ax0 + (int32_t) floorf(x1 - x0 + 0.5f), ay1 = ay0 + (int32_t) floorf(y1 - y0 + 0.5f);
    if (ax1 <= ax0 || ay1 <= ay0) return false;
    bool native = 0 <= r->boundSurface && r->surfaces[r->boundSurface].shift > 0;
#ifdef M0B_CHECK_SMART_RANGE
    // At unit scale and zero offset, the integer and half-integer span edges are
    // exactly representable for the checked range. Other mappings use the emitter's
    // full span loop, including its rounding when it hoists a reciprocal.
    if (fabsf(kx) == 1.0f && fabsf(ky) == 1.0f && ox == 0.0f && oy == 0.0f) {
        float back = native ? 0.5f : 0.0f;
        int firstX = ((native || !r->smart.vertical) && (ax0 & 1)) ? smartLeadingFringe(ax0) : ax0;
        int firstY = (ay0 & 1) ? smartLeadingFringe(ay0) : ay0;
        int pastX = (native && (ax1 & 1)) ? smartTrailingFringe(ax1) : ax1;
        int pastY = (native && (ay1 & 1)) ? smartTrailingFringe(ay1) : ay1;
        float left = smartSpanRoom((float) firstX, back, ox, kx);
        float right = smartSpanRoom((float) pastX, back, ox, kx);
        float top = smartSpanRoom((float) firstY, back, oy, ky);
        float bottom = smartSpanRoom((float) pastY, back, oy, ky);
        gx[0] = gx[3] = minF(left, right);
        gx[1] = gx[2] = maxF(left, right);
        gy[0] = gy[1] = minF(top, bottom);
        gy[2] = gy[3] = maxF(top, bottom);
        return true;
    }
#endif
    float xs[3][5], ys[3][5];
    int32_t nx = native ? nativeSpans(ax0, ax1, tx0, tx1, xs) : fullSpans(ax0, ax1, tx0, tx1, !r->smart.vertical, xs);
    int32_t ny = native ? nativeSpans(ay0, ay1, ty0, ty1, ys) : fullSpans(ay0, ay1, ty0, ty1, true, ys);
    // nativeOffset moves everything drawn at half resolution half a surface
    // pixel right and down; these quads go where they are.
    float back = native ? 0.5f : 0.0f;
    float w = (float) (ax1 - ax0), h = (float) (ay1 - ay0);
    SmartAxis xa[3], ya[3];
    smartAxes((const float (*)[5]) xs, nx, back, ox, kx, ax0, w, px[0] > px[1], xa);
    smartAxes((const float (*)[5]) ys, ny, back, oy, ky, ay0, h, py[0] > py[2], ya);
