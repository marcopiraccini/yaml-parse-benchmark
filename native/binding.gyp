{
  'targets': [{
    'target_name': 'ryml',
    'sources': ['ryml.cc', '../vendor/rapidyaml/rapidyaml.cpp'],
    'include_dirs': ['../vendor/rapidyaml'],
    'cflags_cc': ['-O3', '-std=gnu++20', '-fexceptions', '-Wno-unused-parameter'],
    'cflags_cc!': ['-fno-exceptions'],
    'xcode_settings': {
      'CLANG_CXX_LANGUAGE_STANDARD': 'gnu++20',
      'GCC_ENABLE_CPP_EXCEPTIONS': 'YES',
      'GCC_OPTIMIZATION_LEVEL': '3',
    },
  }, {
    'target_name': 'igname',
    'sources': ['igname.cc'],
    'include_dirs': ['../vendor/igname/include'],
    'cflags_cc': ['-O3', '-std=gnu++20', '-Wno-unused-parameter'],
    'xcode_settings': {
      'CLANG_CXX_LANGUAGE_STANDARD': 'gnu++20',
      'GCC_OPTIMIZATION_LEVEL': '3',
    },
  }]
}
