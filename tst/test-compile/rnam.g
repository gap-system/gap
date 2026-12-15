# record and option names given by an expression
readFoo := {} -> ValueOption("foo");
recName := {} -> rec(("foo") := 42, bar := 1);
optName := {} -> readFoo( : ("foo") := 42);

runtest := function()
    Display(recName());
    Display(optName());
end;
