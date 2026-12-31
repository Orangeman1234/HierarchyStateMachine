# HierarchyStateMachine

## Project Overview

HierarchyStateMachine is a C++20 project containing header-only state machine
libraries and an analyzer:

- [SimpleStateMachine](SimpleStateMachine/README.md) provides flat state
  machines, guards, actions, and tracing.
- [HierarchyStateMachineCore](HierarchyStateMachineCore/README.md) adds
  hierarchical states, internal transitions, history, and orthogonal regions.
- [StateMachineAnalyzer](StateMachineAnalyzer/README.md) produces Markdown
  transition tables and Mermaid state diagrams.

The libraries use the C++ standard library and do not depend on Boost. Their
CMake targets use the platform's thread support. For build instructions, usage,
and limitations, see the project documentation linked above and the
[integration guide](docs/Gide/IntegrationGide.md).

Each library can be installed with `cmake --install` and consumed with CMake
`find_package()`. The package names are `SimpleStateMachine`,
`HierarchyStateMachineCore`, and `StateMachineAnalyzer`; see their linked
documentation for examples. The current package versions are `0.1.0`.

The former `SMStarategyBase` and `StateMachineAnalizer` spellings, including
their headers, namespaces, and CMake targets, have been renamed to
`SMStrategyBase` and `StateMachineAnalyzer` without compatibility aliases.
Existing builds that used the old analyzer directory require a fresh CMake
build directory.

## Original Developer

Original Developer: Atsushi Oshiro

## Copyright

Copyright (c) 2026 Atsushi Oshiro

## License

License: [MIT License](LICENSE)

The project is open-source software. Commercial and non-commercial use, copying,
modification, and redistribution are permitted. The copyright and permission
notices must be preserved as required by the license.

Generated Doxygen documentation in [docs/html](docs/html) and
[SimpleStateMachine/docs/html](SimpleStateMachine/docs/html) includes
third-party JavaScript, including jQuery and related components. These assets
have their own copyright and license notices. Preserve applicable notices and
verify that the required license texts accompany any redistribution of the
generated documentation. The project license does not replace third-party
licenses.

## Disclaimer

The software is provided "AS IS", without warranty. It may contain defects or
vulnerabilities, and no guarantees are made about its functionality, quality,
safety, accuracy, or reliability. Users are responsible for evaluating the
software and their use of it. To the maximum extent permitted by applicable
law, the original developer is not liable for damages arising from its use.
See the [MIT License](LICENSE) for the full warranty disclaimer and limitation
of liability.

## Support Policy

Bug fixes, technical support, responses, updates, and security fixes are not
guaranteed. See [SUPPORT.md](SUPPORT.md) for details.
