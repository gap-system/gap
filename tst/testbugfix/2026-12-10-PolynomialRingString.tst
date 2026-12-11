# A cached polynomial ring kept displaying an indeterminate by its old
# name after the indeterminate was named, see issue #6864.
gap> START_TEST("2026-12-10-PolynomialRingString.tst");
gap> F:=GF(10007);;
gap> x:=Indeterminate(F,1);;
gap> PolynomialRing(F);
GF(10007)[x_1]
gap> String(x);
"x_1"
gap> PolynomialRing(F,"k");
GF(10007)[k]
gap> String(x);
"k"
gap> STOP_TEST("2026-12-10-PolynomialRingString.tst");
