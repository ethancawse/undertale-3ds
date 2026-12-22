// The caption's create-at rows on the console (ctr_m0b_cap.h says how it is reached).
//
// At a create, after the adapter's own (the real CtrM0b_instanceCreated: a creator pair's ask, or the creator kept),
// an instance of an object some create-at row names is asked as the adapter asks (m0bSiteAsk): with this create's
// creator and the running event's own call, read from this create's runner, and kept in the instance. A create with
// no VM, or whose site is no call, is asked by its creator alone (COMPOSE_CODE_NONE), never at a guessed address.
// An instance given a site object turns on the adapter's instance_change hook first (CtrM0b_capTagged; in a pack with a
// creator pair it is on already), so the instance is asked again by its creator alone when it becomes another object,
// and back: a change is never the call's birth. Any other create costs the adapter's declaration and one look at the
// rows. Late text alone: no data, no statics.
#include "ctr_m0b_cap.h"

#include "compose/compose_port_probes.h" // ComposePort_captionDeclaration: the adapter's accepted declaration
#include "ctr_m0b_rule.h"

#define CAP_CODE __attribute__((noinline, section(".text_capanchor")))

void __real_CtrM0b_instanceCreated(Runner* runner, Instance* inst);

CAP_CODE void CtrM0b_capCreated(Runner* runner, Instance* inst) {
    __real_CtrM0b_instanceCreated(runner, inst);
    uint32_t object = (uint32_t) inst->objectIndex;
    const ComposeDeclaration* declaration = ComposePort_captionDeclaration();
    if (!Compose_createAtObject(declaration, object)) return;
    const VMContext* vm = runner->vmContext;
    const Instance* by = vm != nullptr ? vm->currentInstance : nullptr;
    uint32_t creator = m0bRuleCreator(by != nullptr && by != inst, by != nullptr ? by->objectIndex : -1);
    ComposeEventSite made;
    bool has = vm != nullptr && CtrM0b_capSite(vm, &made);
    bool call = has && m0bRuleDrawSite(has, ComposeEvent_siteIsCall(&made), VM_aotIsFront(vm, made.code)) == M0B_DRAW_CALL;
    uint32_t site = Compose_siteObjectAt(declaration, object, creator, call ? (uint32_t) made.code : COMPOSE_CODE_NONE,
                                         call ? made.at : 0u);
    uint32_t kept = m0bRuleSiteKept(site, object);
    if (kept != 0) CtrM0b_capTagged();
    inst->siteObject = (uint16_t) kept;
    inst->creatorObject = (uint16_t) m0bRuleCreatorKept(creator);
    inst->siteAsked = 1;
}

#ifdef CTRPORT_CAP_CREATE_WRAP
// An UNDERTALE m0b recipe without play (CMakeLists.txt, capanchor): no Asgore wrap, so this unit owns the one
// --wrap=CtrM0b_instanceCreated, and the create goes on as in a play recipe.
CAP_CODE void __wrap_CtrM0b_instanceCreated(Runner* runner, Instance* inst) {
    CtrM0b_capCreated(runner, inst);
}
#endif
