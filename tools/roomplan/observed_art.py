"""Reviewed numeric own-art supplements. New pairs require a receipt, two-store prices and scene identities.

Only the named data files are qualified; each object's constant stores are resolved through that store's atlas.
"""
DATA_SHA256 = frozenset((
    'b718f8223a5bb31979ffeed10be6140c857b882fc0d0462b89d6287ae38c81c7',
    '946c738c6d6182f683431320a0e32470bc3deb50f3e8887e61998df0c4e3abc8',
))

# (room, directly placed object): how the pair was seen, never game text or asset names.
OBSERVED_OWN_ART = {
    (53, 951): {
        'evidence': 'observed exact',
        'receipt': 'a play log: the tiles were read from the card in play',
    },
    (96, 951): {
        'evidence': 'static + likely historical',
        'receipt': 'read from the data: the same object, whose tiles were also missed in play',
    },
}
