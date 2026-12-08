#############################################################################
##
##  This file is part of GAP, a system for computational discrete algebra.
##
##  Copyright of GAP belongs to its developers, whose names are too numerous
##  to list here. Please refer to the COPYRIGHT file for details.
##
##  SPDX-License-Identifier: GPL-2.0-or-later
##
##  A group of degree 20 isomorphic to S5 x C2 on 7 points (issue #5708),
##  from tst/testbugfix/2024-05-06-Isom.tst.
##
return Group([ (2,11,20)(3,10,19)(4,9,12)(5,8,13)(6,15,17)(7,14,18),
    (2,20)(3,4)(5,7)(8,18)(9,19)(10,12)(13,14)(15,17),
    (1,2)(3,20)(6,18)(7,19)(8,12)(9,11)(13,15)(16,17) ]);
