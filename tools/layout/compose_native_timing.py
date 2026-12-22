"""Audited retail source identities for native composition proofs.

G255's native event path is the same in these two files. These are source
identities, not permission to omit the emitted start or deadline checks.
"""

# After-Step birth relative to the fresh wind-up sample: Saber, then Buster.
G255_WEAPON_DELAYS = {
    'b718f8223a5bb31979ffeed10be6140c857b882fc0d0462b89d6287ae38c81c7': (30, 20),  # Steam
    '946c738c6d6182f683431320a0e32470bc3deb50f3e8887e61998df0c4e3abc8': (30, 20),  # GOG
}

# A covered read (compose_code.covered_read): by (room index, group), the data.win copies whose
# findings its row lists were checked by hand. Another copy is refused (compose_pack.py).
COVERED_READ_DATA = {
    (141, 48): frozenset({'b718f8223a5bb31979ffeed10be6140c857b882fc0d0462b89d6287ae38c81c7',    # Steam 1.08
                          '946c738c6d6182f683431320a0e32470bc3deb50f3e8887e61998df0c4e3abc8'}),  # GOG 1.08
}
