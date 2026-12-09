# primes.tst
#
gap> START_TEST("primes.tst");

# degenerate ranges
gap> PrimesInRange(1, 0);
[  ]
gap> PrimesInRange(1, 1);
[  ]
gap> PrimesInRange(1, 2);
[ 2 ]
gap> PrimesInRange(2, 2);
[ 2 ]
gap> PrimesInRange(3, 3);
[ 3 ]
gap> PrimesInRange(4, 4);
[  ]
gap> PrimesInRange(8, 10);
[  ]
gap> PrimesInRange(5, 3);
[  ]
gap> PrimesInRange(10^12, 10^6);
[  ]

# negative primes, matching the convention of IsPrimeInt
gap> PrimesInRange(-10, -1);
[ -7, -5, -3, -2 ]
gap> PrimesInRange(-2, -2);
[ -2 ]
gap> PrimesInRange(-2, -1);
[ -2 ]
gap> PrimesInRange(-1, 1);
[  ]
gap> PrimesInRange(0, 1);
[  ]
gap> PrimesInRange(-10, 10);
[ -7, -5, -3, -2, 2, 3, 5, 7 ]
gap> PrimesInRange(-10, 10) = Filtered([-10..10], IsPrime);
true

# [1..100]
gap> PrimesInRange(1, 100) = Filtered([1..100], IsPrime);
true
gap> Length(PrimesInRange(1, 100));
25
gap> PrimesInRange(1, 100){[1..3]};
[ 2, 3, 5 ]

# [100..200]
gap> PrimesInRange(100, 200) = Filtered([100..200], IsPrime);
true
gap> Length(PrimesInRange(100, 200));
21

# [10^6..10^6+100]
gap> PrimesInRange(10^6, 10^6 + 100);
[ 1000003, 1000033, 1000037, 1000039, 1000081, 1000099 ]
gap> PrimesInRange(10^6, 10^6 + 100) = Filtered([10^6..10^6+100], IsPrime);
true

# larger values and intervals
gap> PrimesInRange(10^9, 10^9 + 100) = Filtered([10^9..10^9+100], IsPrime);
true
gap> PrimesInRange(1, 1000) = Primes;
true
gap> PrimesInRange(1, 2 * 10^5) = Filtered([1..2*10^5], IsPrime);
true
gap> PrimesInRange(10^12, 10^12 + 1000) = Filtered([10^12..10^12+1000], IsPrime);
true
gap> PrimesInRange(-10^12, -10^12 + 1000) = Filtered([-10^12..-10^12+1000], IsPrime);
true

# the result is a plain mutable list
gap> IsMutable(PrimesInRange(1, 10));
true

# invalid arguments
gap> PrimesInRange(1, 2.5);
Error, PrimesInRange: <min> and <max> must be integers
gap> PrimesInRange(2.5, 10);
Error, PrimesInRange: <min> and <max> must be integers
gap> PrimesInRange(fail, 10);
Error, PrimesInRange: <min> and <max> must be integers

#
gap> STOP_TEST("primes.tst");
