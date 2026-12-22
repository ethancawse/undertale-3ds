// seamTiles' text (ctr_renderer.c says what it does), included by ctr_renderer.c in two forms.
// SEAM_CAMERA 0 is seamTiles in every build: a tile's format against k's, and emitPageTiles' own tile test under a moved
// set (EPT_TILE_CULL), so its tokens, and in the two-camera build its code and place, are the camera-off build's.
// SEAM_CAMERA 1, the two-camera build's only, is seamTilesCameraForm: each tile's format as k captured it
// (CtrSeam_formats) and the cameras' tile test (CTR_TILE_CULL with CTR_TILE_INSIDE's skip). One text, not a body
// inlined into both: inlining changes GCC's code for the camera-off form (1,680 B where seamTiles alone is 1,652 B).
#if SEAM_CAMERA
static inline __attribute__((always_inline)) void seamTilesCameraForm(SEAM_TILES_PARAMS) {
#else
static void SEAM_TEXT seamTiles(SEAM_TILES_PARAMS) {
#endif
    L1S_NOTE_BEGIN(); float tileW = (float) page->tileW;
    float tileH = (float) page->tileH;
    float w = sx1 - sx0;
    float h = sy1 - sy0;
    if (w == 0.0f || h == 0.0f) return;
    float minX = sx0 < sx1 ? sx0 : sx1, maxX = sx0 < sx1 ? sx1 : sx0;
    float minY = sy0 < sy1 ? sy0 : sy1, maxY = sy0 < sy1 ? sy1 : sy0;
    int32_t tx0 = (int32_t) (minX / tileW), tx1 = (int32_t) ((maxX - 0.001f) / tileW);
    int32_t ty0 = (int32_t) (minY / tileH), ty1 = (int32_t) ((maxY - 0.001f) / tileH);
    if (0 > tx0) tx0 = 0;
    if (0 > ty0) ty0 = 0;
    if (tx1 >= page->tilesX) tx1 = page->tilesX - 1;
    if (ty1 >= page->tilesY) ty1 = page->tilesY - 1;
    if (tx0 > tx1 || ty0 > ty1) return;
    L1S_NOTE_RANGE();
#ifndef CTRPORT_SEAM_CHECK
    CtrTextures_ensureTilesBut(&r->textures, page, tx0, ty0, tx1, ty1, 0);
#endif
    float rw = 1.0f / w, rh = 1.0f / h, rtw = 1.0f / tileW, rth = 1.0f / tileH;
    SEAM_PIN(rw);
    SEAM_PIN(rh);
    SEAM_PIN(rtw);
    SEAM_PIN(rth);
#if SEAM_CAMERA
    const uint8_t (*formats)[2] = CtrSeam_formats[k->slot];
#endif
    for (int32_t ty = ty0; ty1 >= ty; ty++) {
        for (int32_t tx = tx0; tx1 >= tx; tx++) {
            CtrTile* tile = &page->tiles[ty * page->tilesX + tx];
            if (!tile->valid) { L1S_NOTE_BAD(); continue; }
            float ox = (float) tx * tileW, oy = (float) ty * tileH;
            float cx0 = ox, cx1 = ox + tileW, cy0 = oy, cy1 = oy + tileH;
            if (cx0 < minX) cx0 = minX;
            if (cx1 > maxX) cx1 = maxX;
            if (cy0 < minY) cy0 = minY;
            if (cy1 > maxY) cy1 = maxY;
            if (cx0 >= cx1 || cy0 >= cy1) continue;
            float s0 = (cx0 - sx0) * rw, s2 = (cx1 - sx0) * rw, s1 = (cy0 - sy0) * rh, s3 = (cy1 - sy0) * rh;
            SEAM_PIN(s0);
            SEAM_PIN(s1);
            SEAM_PIN(s2);
            SEAM_PIN(s3);
            float dx = sx0 - ox, dy = sy0 - oy;
            SEAM_PIN(dx);
            SEAM_PIN(dy);
            float p0 = w * s0, p2 = w * s2, p1 = h * s1, p3 = h * s3;
            SEAM_PIN(p0);
            SEAM_PIN(p1);
            SEAM_PIN(p2);
            SEAM_PIN(p3);
            float a0 = dx + p0, a2 = dx + p2, a1 = dy + p1, a3 = dy + p3; // texels from the tile's corner
            SEAM_PIN(a0);
            SEAM_PIN(a1);
            SEAM_PIN(a2);
            SEAM_PIN(a3);
            float u0 = a0 * rtw, u1 = a2 * rtw, v0 = a1 * rth, v1 = a3 * rth;
            float qx[4], qy[4];
            seamPosition(px, py, s0, s1, &qx[0], &qy[0]);
            seamPosition(px, py, s2, s1, &qx[1], &qy[1]);
            seamPosition(px, py, s2, s3, &qx[2], &qy[2]);
            seamPosition(px, py, s0, s3, &qx[3], &qy[3]);
#ifdef CTRPORT_DRAWPATH
            // emitPageTiles' test under a moved set (ctr_drawpath.inc: the cull view is a placed one): a part the
            // placed view cannot show is neither made nor drawn, so this copy makes the parts emitPageTiles makes.
#if SEAM_CAMERA
            if (CTR_TILE_CULL(r) && !CTR_TILE_INSIDE && quadOutsideView(r, qx, qy)) L1S_CULLED;
#else
            if (EPT_TILE_CULL(r) && quadOutsideView(r, qx, qy)) L1S_CULLED;
#endif
#endif
            int32_t m = tx - k->tx0, l = ty - k->ty0;
#if SEAM_CAMERA
            bool copied = 0 <= m && k->ntx > m && 0 <= l && k->nty > l && k->data[l][m] == tile->tex.data &&
                          tile->format == CTR_SEAM_TILE_FORMAT(k, formats, l, m);
#else
            bool copied = 0 <= m && k->ntx > m && 0 <= l && k->nty > l && k->data[l][m] == tile->tex.data && tile->format == k->format;
#endif
            C3D_Tex* tex = CtrTextures_drawTex(tile);
            // The copy holds the tile's part at its place on the tile, on a texture of the tile's size: the same
            // texture coordinates read the same texels, under either filter.
            float du0 = u0, dv0 = v0, du1 = u1, dv1 = v1;
            if (copied) tex = (C3D_Tex*) &k->tex;
            // As emitQuad has it, from the coordinates drawn.
            bool multiSafe = dv0 >= MULTI_MIN_V && dv1 >= MULTI_MIN_V && 1.0f >= dv0 && 1.0f >= dv1;
#ifdef CTRPORT_SEAM_CHECK
            (void) r;
            (void) multiSafe;
            (void) tex;
            SeamQuad* q = &((SeamQuad*) rec)[(*nrec)++];
            memcpy(q->x, qx, sizeof(qx));
            memcpy(q->y, qy, sizeof(qy));
            q->u0 = u0, q->v0 = v0, q->u1 = u1, q->v1 = v1;
            q->cu0 = copied ? du0 : -1.0f, q->cv0 = dv0, q->cu1 = du1, q->cv1 = dv1;
            q->c = c;
            q->tx = tx, q->ty = ty;
#else
            // emitQuad's drawing (seamEmitPageTiles has taken its other paths).
            L1S_NOTE(); CtrVertex* v = reserveBatch(r, tex, 6, multiSafe, 1);
            if (v != nullptr) {
                float z = r->vertexZ;
                setVertex(&v[0], qx[0], qy[0], z, du0, dv0, c);
                setVertex(&v[1], qx[1], qy[1], z, du1, dv0, c);
                setVertex(&v[2], qx[2], qy[2], z, du1, dv1, c);
                if (r->batchQuads) {
                    setVertex(&v[3], qx[3], qy[3], z, du0, dv1, c);
                } else {
                    setVertex(&v[3], qx[0], qy[0], z, du0, dv0, c);
                    setVertex(&v[4], qx[2], qy[2], z, du1, dv1, c);
                    setVertex(&v[5], qx[3], qy[3], z, du0, dv1, c);
                }
            }
            r->palNextB = nullptr;
#endif
        }
    }
}
