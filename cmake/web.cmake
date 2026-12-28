file(READ "${shader}.wgsl" wgsl)
configure_file("${template}" index.html @ONLY)
