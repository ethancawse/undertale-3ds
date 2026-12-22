// Included inside splitResolve and splitResolveOn. COMPOSE_SPLIT_ON is NULL for the frame's rows or the copy's row bits.
    const ComposeInterval* iv = frame->interval;
    const ComposePackScene* s = iv->scene;
    out->status = COMPOSE_RESOLVED_OK;
    out->resolver = 0xFFFFu;
    out->classBefore = out->classAfter = 0;
    out->dynamic = out->clears = out->observers = out->writes = out->landed = 0;
    out->source = COMPOSE_SOURCE_NONE;
    out->maps = 0;
    out->pieces = out->own;
    out->count = 0;
    if (o->excursion > 1) {
        refuseExcursion(frame, out);
        return;
    }
    uint32_t observers = 0, extend = 0;
    uint32_t place = chainPlace(frame, site, o, out, &observers, NULL, false, &extend, COMPOSE_SPLIT_ON);
    if (place == COMPOSE_MAX_PLACEMENTS) return; // resolveTwo built and culled the dynamic pieces
    if (place == COMPOSE_PACK_NONE) {
        place = s->defaultPlacement;
        out->status = COMPOSE_RESOLVED_DEFAULT;
    }
    if (place >= s->placementCount) return;
    const ComposePackPlacement* src = &iv->placements[place];
    if (src->stay != 0 && takesStay(frame, o)) src = &iv->placements[src->stay];
    // Compose_frame's build at the split's numbers (templatePlace reads the frame's scale, never writes the frame).
    ComposeProbes probes;
    memset(&probes, 0, sizeof probes);
    probes.viewX = frame->viewX, probes.viewY = frame->viewY;
    probes.have = frame->probeHave;
    memcpy(probes.value, frame->probe, sizeof probes.value);
    FrameBuild fb = {(ComposeFrame*) (uintptr_t) frame, iv, &probes, frame->splitLift, frame->hingeRows, false, false, -1,
                     frame->splitRide, frame->splitTop != 0, frame->splitPlace != 0};
    PlacementSink sink = {NULL, COMPOSE_PLACEMENT_DYNAMIC, out, -1, false};
    buildPlacement(&fb, src, iv->gamePanel, &sink); // the frame's own build, into the answer's pieces
    if (sink.full || fb.probeFault) {
        out->dynamic = 1; // not a table answer a copy can keep / the split's frame would have stopped on it
        return;
    }
    uint32_t n = out->count;
    if (n == 0) {
        out->status = COMPOSE_RESOLVED_CULLED;
        out->writes = COMPOSE_WRITE_LOST;
    } else {
        if (extend & COMPOSE_EXTEND_GEOMETRY) keepExtended(frame, o, out->own, NULL, n, out);
        else cullPieces(frame, o, out->own, NULL, n, out);
    }
    if (out->status == COMPOSE_RESOLVED_CULLED) marginDraw(frame, site, o, place, &fb, out);
