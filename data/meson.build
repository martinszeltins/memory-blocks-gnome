app_id = 'lv.martinsz.MemoryBlocks'
datadir = get_option('datadir')

install_data(app_id + '.desktop', install_dir: datadir / 'applications')
install_data(app_id + '.metainfo.xml', install_dir: datadir / 'metainfo')
install_subdir('icons/hicolor', install_dir: datadir / 'icons')

desktop = find_program('desktop-file-validate', required: false)
if desktop.found()
  test('desktop file', desktop, args: files(app_id + '.desktop'))
endif
appstream = find_program('appstreamcli', required: false)
if appstream.found()
  test('metainfo', appstream, args: ['validate', '--no-net', '--explain', files(app_id + '.metainfo.xml')])
endif
