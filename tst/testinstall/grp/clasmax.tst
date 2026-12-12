#
gap> List(ClassicalMaximals("L",3,2), Size);
[ 24, 24, 21 ]
gap> List(ClassicalMaximals("L",3,3), Size);
[ 432, 432, 39, 24 ]
gap> ClassicalMaximals("L",13,3);
fail
gap> ClassicalMaximals("U",3,3);
fail

# groups covered by the ClassicalMaximals package, but not the stored data
#@if IsPackageMarkedForLoading("ClassicalMaximals", ">= 1.2")
gap> List(ClassicalMaximals("L",3,4), Size);
[ 2880, 2880, 504, 504, 504, 216, 1080, 1080, 1080 ]
gap> List(ClassicalMaximals("2A",2,5), Size);
[ 3000, 720, 7560, 7560, 7560, 2160, 2160, 2160 ]
gap> Length(ClassicalMaximals("B",3,7));
15
gap> Length(ClassicalMaximals("D",4,4));
23
gap> Length(ClassicalMaximals("2D",4,4));
9
gap> G := PSp(6,4);;
gap> SortedList(List(MaximalSubgroupClassReps(G), x -> Index(G, x)));
[ 1365, 2016, 2080, 5525, 16320, 23205, 69888, 2828800, 3168256, 5222400 ]
#@else
gap> ClassicalMaximals("L",3,4);
fail
gap> ClassicalMaximals("L",3,9);
fail
#@fi

#
gap> for d in [1..10] do
>   for p in [2,3,5,7,11] do
>     m := RandomInvertibleMat(d, GF(p));;
>     m := List(m, r->List(r,Int));
>     m2 := UncompressStrMat(CompresStrMat(m,p),p);
>     Assert(0, m = m2);
>   od;
> od;
