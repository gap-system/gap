# A call pushes its options after evaluating its function and arguments,
# and pops them after returning.

pack := function(a...) return a; end;

# an argument changes what the options see
test_args := function(x)
    return pack(Length(x) : foo := Remove(x));
end;

# an argument does not see the options of its own call
test_visible := function()
    return pack(ValueOption("foo") : foo := 1);
end;

test_proc := function(x)
    Print(Length(x), "\n" : foo := Remove(x));
end;

# the options of the caller are restored after the call
test_outer := function()
    return [ pack(ValueOption("foo") : foo := 2), ValueOption("foo") ];
end;

runtest := function()
    Display(test_args([ 1, 2 ]));
    Display(test_visible());
    Display(ValueOption("foo"));
    test_proc([ 1, 2 ]);
    Display(test_outer(: foo := 1));
end;
