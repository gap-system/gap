#@local check, count, e, sideEffect
#
# Test CHECK_ALL_COMMANDS, the parse-only input completeness check: it
# classifies input as INPUT_COMPLETE, INPUT_INCOMPLETE (truncated prefix of
# potentially valid input; a frontend should request more input) or
# INPUT_ERROR, without executing or printing anything.
#
gap> START_TEST("checkinput.tst");
gap> [ INPUT_COMPLETE, INPUT_INCOMPLETE, INPUT_ERROR ];
[ 0, 1, 2 ]
gap> check := function(s)
>      local st;
>      st := CHECK_ALL_COMMANDS(InputTextString(s)).status;
>      if st = INPUT_COMPLETE then return "INPUT_COMPLETE";
>      elif st = INPUT_INCOMPLETE then return "INPUT_INCOMPLETE";
>      elif st = INPUT_ERROR then return "INPUT_ERROR";
>      fi;
>    end;;
gap> count := s -> CHECK_ALL_COMMANDS(InputTextString(s)).statements;;

# complete inputs
gap> check("1+1;");
"INPUT_COMPLETE"
gap> check("1+1;;");
"INPUT_COMPLETE"
gap> check("1+1; 2+2;");
"INPUT_COMPLETE"
gap> check("");
"INPUT_COMPLETE"
gap> check("# comment only\n");
"INPUT_COMPLETE"
gap> check("# comment only");
"INPUT_COMPLETE"
gap> check("1+1; # trailing comment");
"INPUT_COMPLETE"
gap> check("f := function(x) return x; end;;");
"INPUT_COMPLETE"
gap> check("if true then fi;");
"INPUT_COMPLETE"
gap> check("x := 'a';");
"INPUT_COMPLETE"
gap> check("s := \"\"\"a\"\"\";");
"INPUT_COMPLETE"
gap> count("1+1; 2+2;");
2
gap> count("# comment only");
0

# quit, QUIT, help and pragmas parse as complete statements, and like
# everything else they are not executed by the check
gap> check("quit;");
"INPUT_COMPLETE"
gap> check("QUIT;");
"INPUT_COMPLETE"
gap> check("?some help topic");
"INPUT_COMPLETE"
gap> check("#%some pragma\n");
"INPUT_COMPLETE"
gap> check("while true do od;");
"INPUT_COMPLETE"

# nothing is executed and nothing is printed
gap> sideEffect := 0;;
gap> check("sideEffect := 1;");
"INPUT_COMPLETE"
gap> sideEffect;
0
gap> check("Print(999);");
"INPUT_COMPLETE"

# incomplete inputs: open constructs
gap> check("1+");
"INPUT_INCOMPLETE"
gap> check("1+1");
"INPUT_INCOMPLETE"
gap> check("quit");
"INPUT_INCOMPLETE"
gap> check("if 2 >");
"INPUT_INCOMPLETE"
gap> check("if 2 > 1 then");
"INPUT_INCOMPLETE"
gap> check("while true do");
"INPUT_INCOMPLETE"
gap> check("for i in [1..3] do");
"INPUT_INCOMPLETE"
gap> check("repeat");
"INPUT_INCOMPLETE"
gap> check("f := function(x)");
"INPUT_INCOMPLETE"
gap> check("f := x ->");
"INPUT_INCOMPLETE"
gap> check("x := [1, 2");
"INPUT_INCOMPLETE"
gap> check("r := rec(a := 1,");
"INPUT_INCOMPLETE"

# incomplete inputs: end of input hit inside a token
gap> check("s := \"abc");
"INPUT_INCOMPLETE"
gap> check("s := \"\"\"abc\nline2");
"INPUT_INCOMPLETE"
gap> check("x := 'a");
"INPUT_INCOMPLETE"
gap> check("1.5e");
"INPUT_INCOMPLETE"
gap> check("1+1;\\");
"INPUT_INCOMPLETE"

# a complete statement followed by an open construct is incomplete; the
# statement count reports how many statements already parsed completely
gap> check("1+1; if 2 >");
"INPUT_INCOMPLETE"
gap> count("1+1; if 2 >");
1

# genuine syntax errors, including ones followed by valid statements
gap> check("1+;");
"INPUT_ERROR"
gap> check("1+; 2+2;");
"INPUT_ERROR"
gap> check("if then fi;");
"INPUT_ERROR"
gap> check("fi;");
"INPUT_ERROR"
gap> check("od;");
"INPUT_ERROR"
gap> check("f(;");
"INPUT_ERROR"
gap> check("x := \"abc\ndef\";");
"INPUT_ERROR"
gap> check("1+1;\n1+;");
"INPUT_ERROR"
gap> count("1+1;\n1+;");
1

# diagnostics are returned as records instead of being printed
gap> e := CHECK_ALL_COMMANDS(InputTextString("1+;")).diagnostics[1];;
gap> [ e.message, e.isError, e.line, e.pos ];
[ "expression expected", true, 1, 2 ]
gap> e := CHECK_ALL_COMMANDS(InputTextString("1+1;\n1+;")).diagnostics[1];;
gap> [ e.message, e.line ];
[ "expression expected", 2 ]
gap> CHECK_ALL_COMMANDS(InputTextString("if 2 >")).diagnostics[1].message;
"expression expected"
gap> CHECK_ALL_COMMANDS(InputTextString("s := \"abc")).diagnostics[1].message;
"String must end with \" before end of file"
gap> CHECK_ALL_COMMANDS(InputTextString("1+1;")).diagnostics;
[  ]

# without a final newline, the end of an error in the last token is unknown
gap> e := CHECK_ALL_COMMANDS(InputTextString("x := 1 2\n")).diagnostics[1];;
gap> [ e.line, e.pos, e.endLine, e.endPos ];
[ 1, 7, 1, 8 ]
gap> e := CHECK_ALL_COMMANDS(InputTextString("x := 1 2")).diagnostics[1];;
gap> [ e.line, e.pos, e.endLine, e.endPos ];
[ 1, 7, 1, 7 ]

# warnings depending on execution are not reported
gap> CHECK_ALL_COMMANDS(InputTextString(
>        "f := function() return undefined_global_zz; end;")).diagnostics;
[  ]

# the argument must be an input stream
gap> CHECK_ALL_COMMANDS(fail);
Error, CHECK_ALL_COMMANDS: <instream> must be an input stream (not the value '\
fail')

#
gap> STOP_TEST("checkinput.tst");
