# Test '~' in list and record expressions

test_list := function()
    local x;

    x := [ 1, ~ ];
    Display(x);
    Display(IsIdenticalObj(x[2], x));

    x := [ [ 1, 2 ], ~[ 1 ] ];
    Display(x);
end;

test_rec := function()
    local x;

    x := rec( a := 1, b := ~.a, c := ~ );
    Display(x);
    Display(IsIdenticalObj(x.c, x));
end;

inner := function()
    return [ 2, ~[ 1 ] ];
end;

# '~' refers to the outermost literal; calling 'inner' rebinds it and
# must restore it
test_nested := function()
    local x;

    x := [ 1, [ 2, ~[ 1 ] ], inner(), rec( a := 3, b := ~[ 1 ] ), ~[ 1 ] ];
    Display(x);
end;

# while a literal is built, '~' holds the entries assigned so far, not
# the one being evaluated
test_partial := function()
    Display([ 1, 2, Length(~) ]);
    Display([ Length(~), 2 ]);
    Display(rec( a := [ RecNames(~) ], b := rec( c := RecNames(~) ) ));
end;

runtest := function()
    test_list();
    test_rec();
    test_nested();
    test_partial();
end;
