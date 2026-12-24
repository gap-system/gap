#GAPOPTS --packagedirs /nonexistent/pkgdir -l /nonexistent/rootdir;
# GAP starts despite a missing package directory and root directory
Directory( "/nonexistent/pkgdir" ) in GAPInfo.PackageDirectories;
"/nonexistent/rootdir/" in GAPInfo.RootPaths;
