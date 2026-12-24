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

runtest := function()
    test_list();
    test_rec();
    test_nested();
end;
