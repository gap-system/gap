# InstallAtExit functions run however GAP exits while reading a file or
# '-c' string from its command line, and with --norepl.
# RunChild returns the exit code of a child GAP and its at-exit output.
RunChild := function(args)
    local out, stream, code;
    out := "";
    stream := OutputTextString(out, true);
    code := Process(DirectoryCurrent(), GAPInfo.SystemCommandLine[1],
        InputTextNone(), stream,
        Concatenation(["-A", "-b", "-q", "-r", "-K", "1g", "-c",
            "InstallAtExit(function() Print(\"\\nat exit, QUITTING=\", QUITTING, \"\\n\"); end);"],
            args));
    CloseStream(stream);
    return [code, Filtered(SplitString(out, "\n"), l -> StartsWith(l, "at exit"))];
end;;
RunChild(["-c", "QUIT;"]);
RunChild(["-c", "QuitGap(3);"]);
RunChild(["-c", "quit;"]);
RunChild(["-c", "Error(\"x\");"]);
RunChild(["--norepl"]);
file := Filename(DirectoryTemporary(), "quit.g");;
PrintTo(file, "QUIT;\n");
RunChild([file]);
RunChild([]);
