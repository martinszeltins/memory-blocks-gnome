test('scores', executable('test-scores', 'test-scores.c', '../src/mb-scores.c', include_directories: src_inc, dependencies: adw))
test('board', executable('test-board', 'test-board.c', resources, include_directories: src_inc, dependencies: adw), timeout: 90)
executable('replay', 'replay.c', resources, include_directories: src_inc, dependencies: adw, build_by_default: false)
