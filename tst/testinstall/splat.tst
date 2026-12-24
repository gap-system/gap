#@local x,e,h,f,g,l,r,y,ext
gap> START_TEST("splat.tst");
gap> x := [1, 2, 3];; e := [];; h := [1,, 3];;
gap> f := function(a...) return a; end;;

# list expressions, interpreted
gap> [x...];
[ 1, 2, 3 ]
gap> [0, x..., 4, x...];
[ 0, 1, 2, 3, 4, 1, 2, 3 ]
gap> [e...];
[  ]
gap> [0, e..., 4];
[ 0, 4 ]
gap> [0,, h...,, 4];
[ 0,, 1,, 3,, 4 ]
gap> [0,, e...,, 4];
[ 0,,, 4 ]
gap> ["abc"..., [1..3]..., BlistList([1, 2], [2])...];
[ 'a', 'b', 'c', 1, 2, 3, false, true ]
gap> [Enumerator(SymmetricGroup(3))...];
[ (), (1,3), (1,2,3), (2,3), (1,3,2), (1,2) ]
gap> [[x...]...];
[ 1, 2, 3 ]
gap> l := [x...];; IsIdenticalObj(l, x);
false
gap> IsMutable([Immutable(x)...]);
true
gap> [[1, 2], ~[1]..., 3];
[ [ 1, 2 ], 1, 2, 3 ]
gap> [1, ~...];
[ 1, 1 ]

# list expressions, coded
gap> g := function(x, e, h)
>   return [[x...], [0, x..., 4, x...], [e...], [0, e..., 4],
>           [0,, h...,, 4], [0,, e...,, 4], [[x...]...]];
> end;;
gap> g(x, e, h);
[ [ 1, 2, 3 ], [ 0, 1, 2, 3, 4, 1, 2, 3 ], [  ], [ 0, 4 ], [ 0,, 1,, 3,, 4 ], 
  [ 0,,, 4 ], [ 1, 2, 3 ] ]
gap> TNUM_OBJ(g(x, e, h)[3]) = TNUM_OBJ([]);
true
gap> g := function() return [[1, 2], ~[1]..., [0, ~[1]...]]; end;;
gap> g();
[ [ 1, 2 ], 1, 2, [ 0, 1, 2 ] ]
gap> Print(g, "\n");
function (  )
    return [ [ 1, 2 ], ~[1]..., [ 0, ~[1]... ] ];
end

# function calls, interpreted
gap> f(x...);
[ 1, 2, 3 ]
gap> f(0, x..., 4, e..., x...);
[ 0, 1, 2, 3, 4, 1, 2, 3 ]
gap> f(e...);
[  ]
gap> Maximum(x...);
3
gap> \+([2, 3]...);
5
gap> Print(x..., "\n");
123
gap> r := function(arg) return ValueOption("y"); end;;
gap> r(x... : y := 5);
5
gap> f(h...);
Error, List Element: <list>[2] must have an assigned value

# function calls, coded
gap> g := function(x, e)
>   Print(x..., "\n");
>   return [f(x...), f(0, x..., 4, e..., x...), f(e...), Maximum(x...),
>           r(x... : y := 5)];
> end;;
gap> g(x, e);
123
[ [ 1, 2, 3 ], [ 0, 1, 2, 3, 4, 1, 2, 3 ], [  ], 3, 5 ]
gap> g(h, e);
Error, List Element: <list>[2] must have an assigned value
gap> Print(g, "\n");
function ( x, e )
    Print( x..., "\n" );
    return [ f( x... ), f( 0, x..., 4, e..., x... ), f( e... ), 
        Maximum( x... ), r( x... : y := 5 ) ];
end

# a splat takes the entries of its list before later arguments are
# evaluated, also at the prompt
gap> y := [1, 2];; f(y..., Remove(y));
[ 1, 2, 2 ]
gap> y := [1, 2];; f(f(y...)..., Remove(y), y...);
[ 1, 2, 2, 1 ]
gap> y := [1, 2];; f(y... : foo := Remove(y));
[ 1, 2 ]
gap> y := [1, 2];; [y..., Remove(y)];
[ 1, 2, 2 ]
gap> y := [1, 2];; f(1..., Remove(y));
Error, Splatting: <list> must be a list (not the integer 1)
gap> y;
[ 1, 2 ]
gap> g := function(y)
>   return [f(y..., Remove(y)), f(f(y...)..., Remove(y), y...),
>           f(y... : foo := Remove(y)), [y..., Remove(y)]];
> end;;
gap> g([1, 2, 3, 4, 5, 6]);
[ [ 1, 2, 3, 4, 5, 6, 6 ], [ 1, 2, 3, 4, 5, 5, 1, 2, 3, 4 ], [ 1, 2, 3, 4 ], 
  [ 1, 2, 3, 3 ] ]

# a splat of the list being built reads all its entries before writing any
gap> ext := function(x) Append(x, [2, 3]); return x; end;;
gap> [1, ext(~)...];
[ 1, 1, 2, 3 ]
gap> g := {} -> [1, ext(~)...];;
gap> g();
[ 1, 1, 2, 3 ]

# only lists can be splatted
gap> [1...];
Error, Splatting: <list> must be a list (not the integer 1)
gap> [rec()...];
Error, Splatting: <list> must be a list (not a record (plain))
gap> f(1, true...);
Error, Splatting: <list> must be a list (not the value 'true')
gap> g := y -> [y...];;
gap> g(1);
Error, Splatting: <list> must be a list (not the integer 1)
gap> g := y -> f(y...);;
gap> g(rec());
Error, Splatting: <list> must be a list (not a record (plain))

# syntax errors
gap> [1...2];
Syntax error: Only two dots in a range in stream:1
[1...2];
     ^
gap> [x..., 2..3];
Syntax error: Must have no splatted entries in range in stream:1
[x..., 2..3];
        ^^
gap> f(1...2);
Syntax error: ) expected in stream:1
f(1...2);
      ^
gap> f(1......);
Syntax error: ) expected in stream:1
f(1......);
      ^^^
gap> [1...:foo];
Syntax error: ] expected in stream:1
[1...:foo];
     ^
gap> x...;
Syntax error: ; expected in stream:1
x...;
 ^^^

#
gap> STOP_TEST("splat.tst");
