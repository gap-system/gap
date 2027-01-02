lists := function(x, e)
    Display([x...]);
    Display([0, x..., 4, e..., x...]);
    Display([e...]);
    Display([0,, x...,, 4]);
end;

# '~' holds the entries assigned so far
pack := function(a...) return a; end;
extend := function(x) Append(x, [ 2, 3 ]); return x; end;
tilde := function()
    Display([ 1, ~... ]);
    Display([ 1, extend(~)... ]);
    Display([ 1, pack(~...) ]);
    Display([ [ 1, 2 ], ~[ 1 ]..., [ 0, ~[ 1 ]... ] ]);
    Display(rec( a := [ pack(RecNames(~)...) ] ));
end;

calls := function(f, x, e)
    f(x...);
    f(0, x..., 4, e...);
    Display(f(x...));
    Display(f(0, x..., 4, e...));
    Display(f(e...));
end;

# a call pushes its options after evaluating its splats
options := function(f, x)
    f(x... : foo := Remove(x));
    Display(f([ ValueOption("foo") ]... : foo := 1));
end;

# a callable that is not a function, in a global variable, see 'runtest'
customSplat := fail;
global_calls := function(x)
    customSplat(x...);
    Display(customSplat(x...));
end;

runtest := function()
    local f, IsCustomFunction;

    # ensure we don't abort after an error
    BreakOnError := false;

    lists([1, 2, 3], []);
    lists("abc", "");
    CALL_WITH_CATCH(lists, [1, []]);
    tilde();

    f := function(a...) Print(a, "\n"); return a; end;
    calls(f, [1, 2, 3], []);
    calls(f, [1..3], "");
    CALL_WITH_CATCH(calls, [f, rec(), []]);
    CALL_WITH_CATCH(calls, [f, [1,, 3], []]);
    options(f, [1, 2]);

    IsCustomFunction := NewCategory("IsCustomFunction", IsFunction);
    InstallMethod(CallFuncList, [IsCustomFunction, IsList], {func, args} -> args);
    f := Objectify(NewType(NewFamily("CustomFunctionFamily"),
                           IsCustomFunction and IsPositionalObjectRep), []);
    calls(f, [1, 2, 3], []);
    customSplat := f;
    global_calls([1, 2, 3]);
end;
