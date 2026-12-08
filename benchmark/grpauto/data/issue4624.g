#############################################################################
##
##  This file is part of GAP, a system for computational discrete algebra.
##
##  Copyright of GAP belongs to its developers, whose names are too numerous
##  to list here. Please refer to the COPYRIGHT file for details.
##
##  SPDX-License-Identifier: GPL-2.0-or-later
##
##  A group of degree 27 with 366 normal subgroups and an automorphism group
##  of order 8571080448 (issue #4624), from
##  tst/testbugfix/2021-08-05-Automorphisms.tst.
##
return Group([(1,2,3)(4,5,6),(1,7,5)(2,9,4)(3,8,6),
    (10,14,26)(11,24,13)(12,21,15)(16,20,22)(17,27,19)(18,25,23),
    (10,11,16)(12,25,23)(13,20,26)(14,24,22)(15,18,27)]);
