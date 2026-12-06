# Tests for MaximumList and MinimumList w.r.t. a given ordering
#@local lt,ord
gap> START_TEST("maximumlist.tst");
gap> MaximumList([1,3,2], 0, \<);
3
gap> MaximumList([1,3,2], 4, \<);
4
gap> MinimumList([1,3,2], 4, \<);
1
gap> MinimumList([1,3,2], 0, \<);
0
gap> MaximumList([], 4, \<);
4
gap> MinimumList([], 4, \<);
4
gap> MaximumList([,2,,3], 0, \<);
3
gap> MinimumList([,2,,3], 9, \<);
2
gap> lt := function(x, y) return y < x; end;;
gap> MaximumList([1,3,2], 4, lt);
1
gap> MinimumList([1,3,2], 0, lt);
3
gap> MaximumList([], 4, lt);
4
gap> MaximumList([,2,,3], 0, lt);
0
gap> ord := OrderingByLessThanFunctionNC(FamilyObj(1), lt, [IsTotalOrdering]);;
gap> IsTotalOrdering(ord);
true
gap> MaximumList([1,3,2], 4, ord);
1
gap> MinimumList([1,3,2], 0, ord);
3
gap> MaximumList([], 4, ord);
4
gap> MaximumList([,2,,3], 0, ord);
0
gap> STOP_TEST("maximumlist.tst");
