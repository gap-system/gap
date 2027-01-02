#
# Tests for functions defined in src/streams.c
#
gap> START_TEST("kernel/streams.tst");

#
gap> LastSystemError();
rec( message := "no error", number := 0 )

#
gap> str := "";;
gap> out := OutputTextString(str, false);;
gap> SetPrintFormattingStatus(out, false);
gap> CALL_WITH_STREAM(fail, fail, fail);
Error, CALL_WITH_STREAM: <stream> must be an output stream (not the value 'fai\
l')
gap> CALL_WITH_STREAM(out, fail, fail);
Error, CALL_WITH_STREAM: <args> must be a small list (not the value 'fail')
gap> CALL_WITH_STREAM(out, Display, [ [[1,2],[3,4]] ]);
gap> CloseStream(out);
gap> str;
"[ [  1,  2 ],\n  [  3,  4 ] ]\n"

#
gap> CLOSE_LOG_TO();
Error, LogTo: cannot close the logfile
gap> LOG_TO(fail);
Error, LOG_TO: <filename> must be a string (not the value 'fail')
gap> LOG_TO(TmpName());
true
gap> CLOSE_LOG_TO();
true
gap> LOG_TO_STREAM(fail);
Error, LOG_TO_STREAM: <stream> must be an output stream (not the value 'fail')
gap> str := "";; s:=OutputTextString(str, false);;
gap> LOG_TO_STREAM(s);
true
gap> CLOSE_LOG_TO();
true

#
gap> CLOSE_INPUT_LOG_TO();
Error, InputLogTo: cannot close the logfile
gap> INPUT_LOG_TO(fail);
Error, INPUT_LOG_TO: <filename> must be a string (not the value 'fail')
gap> INPUT_LOG_TO(TmpName());
true
gap> CLOSE_INPUT_LOG_TO();
true
gap> INPUT_LOG_TO_STREAM(fail);
Error, INPUT_LOG_TO_STREAM: <stream> must be an output stream (not the value '\
fail')
gap> str := "";; s:=OutputTextString(str, false);;
gap> INPUT_LOG_TO_STREAM(s);
true
gap> CLOSE_INPUT_LOG_TO();
true

#
gap> CLOSE_OUTPUT_LOG_TO();
Error, OutputLogTo: cannot close the logfile
gap> OUTPUT_LOG_TO(fail);
Error, OUTPUT_LOG_TO: <filename> must be a string (not the value 'fail')
gap> OUTPUT_LOG_TO(TmpName());
true
gap> CLOSE_OUTPUT_LOG_TO();
true
gap> OUTPUT_LOG_TO_STREAM(fail);
Error, OUTPUT_LOG_TO_STREAM: <stream> must be an output stream (not the value \
'fail')
gap> str := "";; s:=OutputTextString(str, false);;
gap> OUTPUT_LOG_TO_STREAM(s);
true
gap> CLOSE_OUTPUT_LOG_TO();
true

#
# READ_COMMAND_REAL
#
gap> READ_COMMAND_REAL(true, fail);
Error, READ_COMMAND_REAL: <stream> must be an input stream (not the value 'tru\
e')

#
gap> stream:=InputTextString("1+1;");
InputTextString(0,4)
gap> READ_COMMAND_REAL(stream, false); stream;
[ true, 2 ]
InputTextString(4,4)
gap> READ_COMMAND_REAL(stream, false); stream;
[ false ]
InputTextString(4,4)

#
gap> stream := InputTextString("1+1;2+2;");
InputTextString(0,8)
gap> READ_COMMAND_REAL(stream, false); stream;
[ true, 2 ]
InputTextString(4,8)
gap> READ_COMMAND_REAL(stream, false); stream;
[ true, 4 ]
InputTextString(8,8)
gap> READ_COMMAND_REAL(stream, false); stream;
[ false ]
InputTextString(8,8)

#
gap> READ_COMMAND_REAL(InputTextString("/1;"), false); # intentional syntax error
Syntax error: expression expected in stream:1
/1;
^
[ true ]
gap> READ_COMMAND_REAL(InputTextString("quit;"), false);
[ true ]
gap> READ_COMMAND_REAL(InputTextString("QUIT;"), false);
[ false ]

#
gap> READ(fail);
Error, READ: <input> must be a string or an input stream (not the value 'fail'\
)
gap> READ("/this/path/does/not/exist!");
false
gap> READ(InputTextString(""));
true
gap> stream := InputTextString("function() end;");
InputTextString(0,15)
gap> READ(stream);
true
gap> LastReadValue;
function(  ) ... end
gap> NameFunction(LastReadValue);
"unknown"
gap> stream := InputTextString("function() end;");
InputTextString(0,15)
gap> READ(stream);
true
gap> func := LastReadValue;;
gap> NameFunction(func);
"func"

#
gap> READ_STREAM_LOOP(fail, fail, fail);
Error, READ_STREAM_LOOP: <instream> must be an input stream (not the value 'fa\
il')
gap> READ_STREAM_LOOP(InputTextString(""), fail, fail);
Error, READ_STREAM_LOOP: <outstream> must be an output stream (not the value '\
fail')

#
gap> READ_AS_FUNC(fail);
Error, READ_AS_FUNC: <input> must be a string or an input stream (not the valu\
e 'fail')
gap> READ_AS_FUNC("/this/path/does/not/exist!");
false
gap> func := READ_AS_FUNC(InputTextString(""));
function(  ) ... end
gap> NameFunction(func);
"func"

#
gap> READ_GAP_ROOT(fail);
Error, READ_GAP_ROOT: <filename> must be a string (not the value 'fail')

#
gap> RemoveFile(fail);
Error, RemoveFile: <filename> must be a string (not the value 'fail')
gap> CreateDir(fail);
Error, CreateDir: <filename> must be a string (not the value 'fail')
gap> RemoveDir(fail);
Error, RemoveDir: <filename> must be a string (not the value 'fail')
gap> IS_DIR(fail);
Error, IS_DIR: <path> must be a string (not the value 'fail')

#
gap> tmpdir := MakeImmutable(TmpDirectory());;
gap> subdir := MakeImmutable(Concatenation(tmpdir, "/subdir"));;
gap> CreateDir(subdir);
true
gap> IS_DIR(subdir);
true
gap> RemoveDir(subdir);
true
gap> IS_DIR(subdir);
false
gap> CreateDir(subdir);
true
gap> FileString(Concatenation(subdir, "/file"), "data");
4
gap> IS_DIR(subdir);
true
gap> RemoveDirectoryRecursively(tmpdir);
true
gap> IS_DIR(subdir);
false
gap> IS_DIR(tmpdir);
false

#
gap> IsExistingFile(fail);
Error, IsExistingFile: <filename> must be a string (not the value 'fail')
gap> IsReadableFile(fail);
Error, IsReadableFile: <filename> must be a string (not the value 'fail')
gap> IsWritableFile(fail);
Error, IsWritableFile: <filename> must be a string (not the value 'fail')
gap> IsExecutableFile(fail);
Error, IsExecutableFile: <filename> must be a string (not the value 'fail')
gap> IsDirectoryPathString(fail);
Error, IsDirectoryPathString: <filename> must be a string (not the value 'fail\
')
gap> LIST_DIR(fail);
Error, LIST_DIR: <dirname> must be a string (not the value 'fail')

#
gap> CLOSE_FILE(fail);
Error, CLOSE_FILE: <fid> must be a small integer (not the value 'fail')
gap> INPUT_TEXT_FILE(fail);
Error, INPUT_TEXT_FILE: <filename> must be a string (not the value 'fail')
gap> IS_END_OF_FILE(fail);
Error, IS_END_OF_FILE: <fid> must be a small integer (not the value 'fail')
gap> IS_END_OF_FILE(-1);
fail
gap> IS_END_OF_FILE(0);
false
gap> IS_END_OF_FILE(254);
fail
gap> OUTPUT_TEXT_FILE(fail, fail, fail);
Error, OUTPUT_TEXT_FILE: <filename> must be a string (not the value 'fail')
gap> OUTPUT_TEXT_FILE("test", fail, fail);
Error, OUTPUT_TEXT_FILE: <append> must be 'true' or 'false' (not the value 'fa\
il')
gap> OUTPUT_TEXT_FILE("test", true, fail);
Error, OUTPUT_TEXT_FILE: <comp> must be 'true' or 'false' (not the value 'fail\
')

#
gap> POSITION_FILE(fail);
Error, POSITION_FILE: <fid> must be a small integer (not the value 'fail')
gap> POSITION_FILE(-1);
fail
gap> IsInt(POSITION_FILE(4));
true
gap> POSITION_FILE(254);
fail

#
gap> READ_BYTE_FILE(fail);
Error, READ_BYTE_FILE: <fid> must be a small integer (not the value 'fail')
gap> READ_BYTE_FILE(-1);
fail

#
gap> READ_LINE_FILE(fail);
Error, READ_LINE_FILE: <fid> must be a small integer (not the value 'fail')
gap> READ_ALL_FILE(fail,fail);
Error, READ_ALL_FILE: <fid> must be a small integer (not the value 'fail')
gap> READ_ALL_FILE(1,fail);
Error, READ_ALL_FILE: <limit> must be a small integer (not the value 'fail')
gap> SEEK_POSITION_FILE(fail,fail);
Error, SEEK_POSITION_FILE: <fid> must be a small integer (not the value 'fail'\
)
gap> SEEK_POSITION_FILE(1,fail);
Error, SEEK_POSITION_FILE: <pos> must be a small integer (not the value 'fail'\
)

#
gap> WRITE_BYTE_FILE(fail,fail);
Error, WRITE_BYTE_FILE: <fid> must be a small integer (not the value 'fail')
gap> WRITE_BYTE_FILE(1,fail);
Error, WRITE_BYTE_FILE: <ch> must be a small integer (not the value 'fail')
gap> WRITE_BYTE_FILE(-1,65);
fail
gap> WRITE_BYTE_FILE(0,65);
true
gap> WRITE_BYTE_FILE(254,65);
fail

#
gap> READ_STRING_FILE(fail);
Error, READ_STRING_FILE: <fid> must be a small integer (not the value 'fail')

#
gap> FD_OF_FILE(fail);
Error, FD_OF_FILE: <fid> must be a small integer (not the value 'fail')

#
gap> ExecuteProcess(fail,fail,fail,fail,fail);
Error, ExecuteProcess: <dir> must be a string (not the value 'fail')
gap> ExecuteProcess("",fail,fail,fail,fail);
Error, ExecuteProcess: <prg> must be a string (not the value 'fail')
gap> ExecuteProcess("","",fail,fail,fail);
Error, ExecuteProcess: <in> must be a small integer (not the value 'fail')
gap> ExecuteProcess("","",0,fail,fail);
Error, ExecuteProcess: <out> must be a small integer (not the value 'fail')
gap> ExecuteProcess("","",0,0,fail);
Error, ExecuteProcess: <args> must be a plain list (not the value 'fail')
gap> ExecuteProcess("","",0,0,[1]);
Error, ExecuteProcess: <tmp> must be a string (not the integer 1)

# GAP_abspath
gap> GAP_abspath(fail);
Error, GAP_abspath: <path> must be a string (not the value 'fail')
gap> GAP_abspath("/a/./b/../c");
"/a/./b/../c"
gap> GAP_abspath("~/a");
"~/a"
gap> cwd := Filename(Directory(GAP_getcwd()), "");;
gap> GAP_abspath("a/b") = Concatenation(cwd, "a/b");
true
gap> GAP_abspath("./a/b") = Concatenation(cwd, "a/b");
true
gap> GAP_abspath("") = cwd;
true
#@if ARCH_IS_WINDOWS()
gap> GAP_abspath("C:/a");
"C:/a"
gap> GAP_abspath("\\\\server\\share");
"\\\\server\\share"
gap> GAP_abspath("\\a");
"\\a"
#@fi

#
# READ_EVAL_COMMANDS
#
gap> statusName := st -> ["OK", "ERROR", "RETURN", "QUIT", "QQUIT", "EOF"][st + 1];;
gap> List([COMMAND_STATUS_OK, COMMAND_STATUS_ERROR, COMMAND_STATUS_RETURN,
>          COMMAND_STATUS_QUIT, COMMAND_STATUS_QQUIT, COMMAND_STATUS_EOF],
>      statusName);
[ "OK", "ERROR", "RETURN", "QUIT", "QQUIT", "EOF" ]
gap> recs := [];;
gap> collect := function(r) Add(recs, r); return true; end;;
gap> READ_EVAL_COMMANDS(InputTextString("1+1; x := 5;; Print(\"hi\\n\"); 1/0; 3;"),
>        rec(captureOutput := true, captureErrors := true), collect);
true
gap> List(recs, r -> statusName(r.status));
[ "OK", "OK", "OK", "ERROR", "OK" ]
gap> List(recs, r -> IsBound(r.value));
[ true, true, false, false, true ]
gap> recs[1].value; recs[2].value; recs[5].value;
2
5
3
gap> List(recs{[1, 2, 3, 5]}, r -> r.dualSemicolon);
[ false, true, false, false ]
gap> recs[3].output;
"hi\n"
gap> recs[4].errors;
"Error, Rational operations: <divisor> must not be zero\n"
gap> ForAll(recs, r -> IsBound(r.output) and IsBound(r.errors));
true
gap> ForAll(recs, r -> IsInt(r.time) and r.time >= 0);
true

# The raw first token distinguishes help, pragmas and ordinary statements.
gap> symbols := GAPInfo.KernelInfo.ScannerSymbols;;
gap> recs := [];;
gap> READ_EVAL_COMMANDS(InputTextString(Concatenation(
>        "# comment\n?__read_eval_symbol_test__\n#% pragma\n",
>        "symbol_test := 1; return 2; quit;")),
>        rec(captureOutput := true, captureErrors := true), collect);
true
gap> List(recs, r -> r.symbol) = [symbols.S_HELP, symbols.S_PRAGMA,
>        symbols.S_IDENT, symbols.S_RETURN, symbols.S_QUIT];
true
gap> List(recs, r -> statusName(r.status));
[ "OK", "OK", "OK", "RETURN", "QUIT" ]
gap> recs := [];;
gap> READ_EVAL_COMMANDS(InputTextString("/1;"), rec(captureErrors := true), collect);
true
gap> recs[1].symbol = symbols.S_DIV; statusName(recs[1].status);
true
"ERROR"

# without capture, output and errors go where they normally do
gap> recs := [];;
gap> READ_EVAL_COMMANDS(InputTextString("Print(\"hi\\n\"); 1/0;"), rec(), collect);
hi
Error, Rational operations: <divisor> must not be zero
true
gap> ForAny(recs, r -> IsBound(r.output) or IsBound(r.errors));
false

# syntax errors are captured too, without line breaking
gap> recs := [];;
gap> READ_EVAL_COMMANDS(InputTextString("y := ; 4;"), rec(captureErrors := true), collect);
true
gap> List(recs, r -> statusName(r.status));
[ "ERROR", "OK" ]
gap> StartsWith(recs[1].errors, "Syntax error: expression expected");
true

# returning false stops reading
gap> recs := [];;
gap> READ_EVAL_COMMANDS(InputTextString("1; 1/0; marker := 1;"), rec(captureErrors := true),
>        function(r) Add(recs, r); return r.status <> COMMAND_STATUS_ERROR; end);
true
gap> List(recs, r -> statusName(r.status)); IsBound(marker);
[ "OK", "ERROR" ]
false

# quit and QUIT are reported, then reading stops
gap> recs := [];;
gap> READ_EVAL_COMMANDS(InputTextString("1; quit; 2;"), rec(), collect);
true
gap> List(recs, r -> statusName(r.status));
[ "OK", "QUIT" ]
gap> recs := [];;
gap> READ_EVAL_COMMANDS(InputTextString("1; QUIT; 2;"), rec(), collect);
true
gap> List(recs, r -> statusName(r.status));
[ "OK", "QQUIT" ]

# Top-level return has its own status; the callback controls continuation.
gap> recs := [];;
gap> READ_EVAL_COMMANDS(InputTextString("return 3; return; return 5;; 7;"),
>        rec(), collect);
true
gap> List(recs, r -> statusName(r.status));
[ "RETURN", "RETURN", "RETURN", "OK" ]
gap> recs[1].value; IsBound(recs[2].value); recs[3].value; recs[4].value;
3
false
5
7
gap> List(recs, r -> r.dualSemicolon);
[ false, false, true, false ]
gap> recs := [];;
gap> READ_EVAL_COMMANDS(InputTextString("return 3; return_marker := 1;"), rec(),
>        function(r) Add(recs, r); return r.status <> COMMAND_STATUS_RETURN; end);
true
gap> List(recs, r -> statusName(r.status)); IsBound(return_marker);
[ "RETURN" ]
false
gap> recs := [];;
gap> READ_EVAL_COMMANDS(InputTextString("(function() return 11; end)();"),
>        rec(), collect);
true
gap> statusName(recs[1].status); recs[1].value;
"OK"
11

# The callback runs after ERROR_OUTPUT has been restored. The SIGINT cleanup
# path is exercised separately in tst/testspecial/read-eval-interrupt.g.
gap> old := ERROR_OUTPUT;;
gap> READ_EVAL_COMMANDS(InputTextString("1;"), rec(captureErrors := true),
>        function(r) Error("in callback"); end);
Error, in callback
gap> IsIdenticalObj(ERROR_OUTPUT, old);
true

# argument checking
gap> READ_EVAL_COMMANDS(fail, rec(), collect);
Error, READ_EVAL_COMMANDS: <instream> must be an input stream (not the value '\
fail')
gap> READ_EVAL_COMMANDS(InputTextString("1;"), fail, collect);
Error, READ_EVAL_COMMANDS: <options> must be a plain record (not the value 'fa\
il')
gap> READ_EVAL_COMMANDS(InputTextString("1;"), rec(), fail);
Error, READ_EVAL_COMMANDS: <callback> must be a function (not the value 'fail'\
)

# Unknown option names are ignored.
gap> READ_EVAL_COMMANDS(InputTextString("1;"), rec(capture := true), collect);
true
gap> READ_EVAL_COMMANDS(InputTextString("1;"), rec(echo := 1), collect);
Error, READ_EVAL_COMMANDS: <options>.echo must be 'true' or 'false' (not the i\
nteger 1)
gap> READ_EVAL_COMMANDS(InputTextString("1;"), rec(), r -> 7);
Error, READ_EVAL_COMMANDS: <callback> must return 'true' or 'false' (not the i\
nteger 7)

#
# READ_EVAL_ONE_COMMAND
#
gap> readAll := function(s, options)
>      local recs, r;
>      recs := [];
>      repeat
>        r := READ_EVAL_ONE_COMMAND(s, options);
>        Add(recs, r);
>      until r.status = COMMAND_STATUS_EOF;
>      return recs;
>    end;;
gap> recs := readAll(InputTextString("1+1; x := 5;; Print(\"hi\\n\"); 1/0; 3;"),
>        rec(captureOutput := true, captureErrors := true));;
gap> List(recs, r -> statusName(r.status));
[ "OK", "OK", "OK", "ERROR", "OK", "EOF" ]
gap> recs[1].value; recs[2].dualSemicolon; recs[3].output; recs[4].errors;
2
true
"hi\n"
"Error, Rational operations: <divisor> must not be zero\n"
gap> ForAll(recs{[1 .. 5]}, r -> IsInt(r.time) and r.time >= 0);
true
gap> recs[6];
rec( status := 5 )

# a statement spanning lines; quit and return do not stop reading
gap> recs := readAll(InputTextString(
>        "f := function(a)\n  return a+1;\nend;; f(2); quit; return 4; 5;"),
>        rec());;
gap> List(recs, r -> statusName(r.status));
[ "OK", "OK", "QUIT", "RETURN", "OK", "EOF" ]
gap> recs[2].value; recs[4].value; recs[5].value;
3
4
5

# reading continues after a syntax error
gap> recs := readAll(InputTextString("y := ; 4;"), rec(captureErrors := true));;
gap> List(recs, r -> statusName(r.status));
[ "ERROR", "OK", "EOF" ]
gap> StartsWith(recs[1].errors, "Syntax error: expression expected");
true
gap> recs[2].value;
4

# incomplete input is a syntax error; blank input is at its end
gap> List(readAll(InputTextString("if true then"), rec(captureErrors := true)),
>      r -> statusName(r.status));
[ "ERROR", "EOF" ]
gap> List(readAll(InputTextString(""), rec()), r -> statusName(r.status));
[ "EOF" ]
gap> List(readAll(InputTextString(" \n# comment\n"), rec()),
>      r -> statusName(r.status));
[ "EOF" ]

# unused input on the line is returned to a file stream
gap> fn := Filename(DirectoryTemporary(), "read-eval-one.g");;
gap> PrintTo(fn, "one_a := 1; one_b := 2;\none_c := 3;\n");
gap> s := InputTextFile(fn);;
gap> List([1 .. 4], i -> statusName(READ_EVAL_ONE_COMMAND(s, rec()).status));
[ "OK", "OK", "OK", "EOF" ]
gap> [one_a, one_b, one_c];
[ 1, 2, 3 ]
gap> CloseStream(s);

# argument checking
gap> READ_EVAL_ONE_COMMAND(fail, rec());
Error, READ_EVAL_ONE_COMMAND: <instream> must be an input stream (not the valu\
e 'fail')
gap> READ_EVAL_ONE_COMMAND(InputTextString("1;"), fail);
Error, READ_EVAL_ONE_COMMAND: <options> must be a plain record (not the value \
'fail')
gap> READ_EVAL_ONE_COMMAND(InputTextString("1;"), rec(captureOutput := 1));
Error, READ_EVAL_ONE_COMMAND: <options>.captureOutput must be 'true' or 'false\
' (not the integer 1)

#
gap> STOP_TEST("kernel/streams.tst");
