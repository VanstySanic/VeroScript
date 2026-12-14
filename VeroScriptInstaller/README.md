# VeroScriptInstaller

Manifest-driven installer application and command-line tools for installation, update, repair and removal. Product definitions and transaction services are maintained together.

## Documentation

[Documentation index](Resources/Docs/README.md)

| Language | User | Developer |
| --- | --- | --- |
| en-US | [User guide](Resources/Docs/User/en-US/index.md) | [Developer guide](Resources/Docs/Developer/en-US/index.md) |
| de-DE | [Benutzerhandbuch](Resources/Docs/User/de-DE/index.md) | [Entwicklerhandbuch](Resources/Docs/Developer/de-DE/index.md) |
| es-ES | [Guía de usuario](Resources/Docs/User/es-ES/index.md) | [Guía de desarrollo](Resources/Docs/Developer/es-ES/index.md) |
| fr-FR | [Guide utilisateur](Resources/Docs/User/fr-FR/index.md) | [Guide de développement](Resources/Docs/Developer/fr-FR/index.md) |
| it-IT | [Guida utente](Resources/Docs/User/it-IT/index.md) | [Guida per gli sviluppatori](Resources/Docs/Developer/it-IT/index.md) |
| ja-JP | [ユーザーガイド](Resources/Docs/User/ja-JP/index.md) | [開発者ガイド](Resources/Docs/Developer/ja-JP/index.md) |
| ko-KR | [사용자 안내](Resources/Docs/User/ko-KR/index.md) | [개발자 안내](Resources/Docs/Developer/ko-KR/index.md) |
| pt-BR | [Guia do usuário](Resources/Docs/User/pt-BR/index.md) | [Guia do desenvolvedor](Resources/Docs/Developer/pt-BR/index.md) |
| ru-RU | [Руководство пользователя](Resources/Docs/User/ru-RU/index.md) | [Руководство разработчика](Resources/Docs/Developer/ru-RU/index.md) |
| zh-CN | [用户文档](Resources/Docs/User/zh-CN/index.md) | [开发文档](Resources/Docs/Developer/zh-CN/index.md) |
| zh-TW | [使用者文件](Resources/Docs/User/zh-TW/index.md) | [開發文件](Resources/Docs/Developer/zh-TW/index.md) |

## Installation maintenance formats

VeroScript 0.8.1 continues writing installation record schema 2 and transaction
journal schema 2 with stage ownership version 2 (introduced in 0.4.1). Each
version is required when reading its file. Maintain earlier installations and
recover their interrupted transactions with the installer or maintenance program
from the original release. A sibling directory can host a new installation when
the installer can establish that the older journal protects separate paths. If
the journal's paths cannot be verified, choose a location outside the affected
parent.

## License

[MIT license](../LICENSE) · [Third-party notices](../Resources/Licenses/README.md)
