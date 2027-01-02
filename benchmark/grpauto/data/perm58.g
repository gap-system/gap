#############################################################################
##
##  This file is part of GAP, a system for computational discrete algebra.
##
##  Copyright of GAP belongs to its developers, whose names are too numerous
##  to list here. Please refer to the COPYRIGHT file for details.
##
##  SPDX-License-Identifier: GPL-2.0-or-later
##
##  A group of degree 58 whose automorphism group has order
##  2880000, from benchmark/grpauto/permiso.tst of GAP 4.16.
##
return Group(
    (1, 3, 8, 21, 37, 43, 36, 35)(2, 6, 15, 30, 41, 29, 19, 4)
    (5, 7, 18, 34, 46, 32, 38, 25)(9, 23, 39, 28, 27, 42, 12, 14)
    (10, 26, 17, 20, 24, 33, 13, 11)(16, 31, 45, 48, 44, 47, 40, 22)(50, 53)
    (51, 52)(55, 56)(57, 58),
    (1, 4, 11, 28, 37, 30, 20, 14)(2, 3, 9, 24, 41, 43, 27, 10)
    (5, 13, 26, 31, 46, 17, 33, 47)(6, 16, 32, 15, 29, 44, 7, 19)
    (8, 22, 38, 21, 36, 48, 18, 35)(12, 23, 40, 25, 39, 42, 45, 34)(49, 51)
    (50, 52)(54, 55)(56, 57),
    (1, 2, 5, 12, 26)(3, 7, 17, 6, 14)(4, 10, 25, 35, 42)(8, 20, 9, 18, 15)
    (11, 27, 38, 19, 36)(13, 29, 28, 43, 32)(21, 23, 30, 24, 34)
    (33, 37, 41, 46, 39)(49, 50, 52, 51, 53) );
