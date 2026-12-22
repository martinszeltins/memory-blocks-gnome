adw = dependency('libadwaita-1', version: '>= 1.6')
resources = gnome.compile_resources('memory-blocks-resources', 'memory-blocks.gresource.xml', c_name: 'memory_blocks')
game_sources = files('mb-board.c', 'mb-scores.c')
src_inc = include_directories('.')

executable('memory-blocks', 'main.c', 'mb-window.c', game_sources, resources, dependencies: adw, install: true)
