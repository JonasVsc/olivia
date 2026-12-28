file(READ triangle.wgsl wgsl)
configure_file("${template}" index.html @ONLY)
