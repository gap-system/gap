# proc calls
p0 := function(f)
    Print("p0\n");
    f();
end;

p1 := function(f)
    Print("p1\n");
    f(1);
end;

p7 := function(f)
    Print("p7\n");
    f(1,2,3,4,5,6,7);
end;

# func calls
f0 := function(f)
    Print("f0\n");
    Display(f());
end;

f1 := function(f)
    Print("f1\n");
    Display(f(1));
end;

f7 := function(f)
    Print("f7\n");
    Display(f(1,2,3,4,5,6,7));
end;

# calls to a global variable; assigned here so reading this file does not
# warn about an unbound global
globalFunc := ReturnTrue;

gp0 := function()
    Print("gp0\n");
    globalFunc();
end;

gp1 := function()
    Print("gp1\n");
    globalFunc(1);
end;

gp7 := function()
    Print("gp7\n");
    globalFunc(1,2,3,4,5,6,7);
end;

gf0 := function()
    Print("gf0\n");
    Display(globalFunc());
end;

gf1 := function()
    Print("gf1\n");
    Display(globalFunc(1));
end;

gf7 := function()
    Print("gf7\n");
    Display(globalFunc(1,2,3,4,5,6,7));
end;

runtest := function()
    local IsCustomFunction, f;

    Print("test with a regular function\n");
    f := ReturnTrue;

    p0(f);
    p1(f);
    p7(f);

    f0(f);
    f1(f);
    f7(f);

    globalFunc := f;
    gp0();
    gp1();
    gp7();

    gf0();
    gf1();
    gf7();

    Print("test with a custom function\n");
    IsCustomFunction := NewCategory("IsCustomFunction", IsFunction);;
    InstallMethod(CallFuncList, [IsCustomFunction, IsList], {func, args} -> args);
    f := Objectify(NewType(NewFamily("CustomFunctionFamily"),
                           IsCustomFunction and IsPositionalObjectRep), []);;

    p0(f);
    p1(f);
    p7(f);

    f0(f);
    f1(f);
    f7(f);

    globalFunc := f;
    gp0();
    gp1();
    gp7();

    gf0();
    gf1();
    gf7();

    BreakOnError := false;

    Print("test with a non-function\n");
    CALL_WITH_CATCH(function() p0(fail); end, []);
    CALL_WITH_CATCH(function() p1(fail); end, []);
    CALL_WITH_CATCH(function() p7(fail); end, []);

    CALL_WITH_CATCH(function() f0(fail); end, []);
    CALL_WITH_CATCH(function() f1(fail); end, []);
    CALL_WITH_CATCH(function() f7(fail); end, []);

    globalFunc := fail;
    CALL_WITH_CATCH(gp0, []);
    CALL_WITH_CATCH(gp1, []);
    CALL_WITH_CATCH(gp7, []);

    CALL_WITH_CATCH(gf0, []);
    CALL_WITH_CATCH(gf1, []);
    CALL_WITH_CATCH(gf7, []);

end;
