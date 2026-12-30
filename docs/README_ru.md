<div align="center">

<img width="160" height="160" align="center" src="./assets/favicon.webp" alt="Favicon">

<h1>
<a style="color:#f5c2e7" href="https://freesmlauncher.org/">Freesm Launcher</a>
</h1>

Форк Prism Launcher'а, который **позволяет играть с офлайн-аккаунтом без ограничений**, поддерживает кастомные сервера авторизации и расширяет кастомизацию

Этот форк **не** поддерживается Prism Launcher'ом

Основан на Prism Launcher **12.0.0**

<p align="center">
<a style="color:#f5c2e7" href="./README.md">English</a> | <strong>Русский</strong>
</p>

<div>

[![GitHub Repo stars](https://img.shields.io/github/stars/freesmteam/freesmlauncher?label=Stars&style=for-the-badge&color=%23f5c2e7&logo=data%3Aimage%2Fsvg%2Bxml%3Bbase64%2CPD94bWwgdmVyc2lvbj0iMS4wIiBlbmNvZGluZz0idXRmLTgiPz4KPHN2ZyBoZWlnaHQ9IjI0IiB2aWV3Qm94PSIwIC05NjAgOTYwIDk2MCIgd2lkdGg9IjI0IiB4bWxucz0iaHR0cDovL3d3dy53My5vcmcvMjAwMC9zdmciPgogIDxwYXRoIGQ9Im0zNTQtMjQ3IDEyNi03NiAxMjYgNzctMzMtMTQ0IDExMS05Ni0xNDYtMTMtNTgtMTM2LTU4IDEzNS0xNDYgMTMgMTExIDk3LTMzIDE0M1pNMjMzLTgwbDY1LTI4MUw4MC01NTBsMjg4LTI1IDExMi0yNjUgMTEyIDI2NSAyODggMjUtMjE4IDE4OSA2NSAyODEtMjQ3LTE0OUwyMzMtODBabTI0Ny0zNTBaIiBzdHlsZT0iZmlsbDogcmdiKDI0NSwgMTk0LCAyMzEpOyIvPgo8L3N2Zz4%3D)](https://github.com/freesmteam/freesmlauncher/stargazers)
![DRM Free Badge](https://img.shields.io/badge/drm-free-%23f5c2e7?style=for-the-badge)

</div>

</div>

## What's New

В этом форке для Windows x64 доступны **Minecraft · Java** и **Horizon · Rust**. Нужна ваша копия Java Edition. Файлы Minecraft, аккаунты и миры в поставку не входят.

1. Выберите профиль Ely.by или Microsoft. Для Ely.by второй аккаунт не нужен.
2. Откройте «Создать сборку → Horizon · Rust». В официальном каталоге указаны версия игры и идентификатор сборки. Старые ночные версии со временем исчезают. При переносе сохраняйте папку с установленными версиями.
3. Для Ely.by доступны Elyhorizon 1.1.1 на 26.3 и Horizon 26.4.1 с загрузкой скина через Freesm. На 26.4.1 локальный сервис передаёт игре временный билет, а скин и модель classic/slim загружаются из публичного профиля. Сервер должен поддерживать Ely.by. Для Realms и подписанного чата требуется Microsoft.
4. При первом запуске Java 25 подготовит ресурсы. Сама игра работает на Rust. Перед сменой версии сохраните резервную копию миров.

[Скачать версию для Windows x64](https://github.com/JustASocial/FreesmLauncher/releases/latest). Для автообновлений установите через Setup. В параметрах лаунчера можно отключить автоматическую проверку или изменить интервал. После проверки SHA-256 новая версия форка устанавливается при выходе. Подождите завершения распаковки перед повторным запуском. Папка UserData переносится, предыдущая установка остаётся рядом. Конфликты с исходным Freesm требуют ручного слияния.

Загрузка ресурсов поддерживает до 16 параллельных соединений с узлами Mojang по умолчанию. Существующий лимит в настройках сохраняется. Недостающие локальные ресурсы сверяются по SHA-1 с кэшами FreesmLauncher, PrismLauncher и Minecraft. См. [изменения для Ely.by и Translator](../integrations/README.md).

### Моды Horizon

В Rust-сборках «Изменить» показывает установленные моды, текстуры и шейдеры. Нажмите «Скачать» и откройте третью вкладку Horizon. В ней есть поиск по полному индексу и фильтры по типу проекта. Совместимость и контрольные суммы проверяет Horizon. Датапаки устанавливаются в выбранный мир, модпаки создают отдельный профиль Horizon CLI.

Вкладки Modrinth и CurseForge позволяют выбрать файл. Для CurseForge требуется API-ключ в настройках. Можно добавить файл с диска. Для JAR запускается проверка horizon-port-pack. Для совместимого содержимого Rust-модуль создаёт .hmod и заново читает архив через библиотеку Horizon. Частичный перенос требует подтверждения. Из отчёта доступен поиск порта по ID. Код Java и зависимости автоматически не переводятся. Для экспорта Fabric в Rust укажите horizon-port.jar из отдельно установленного [Horizon Translator](https://github.com/merenotnoonereal/Horizon-Translator). Проверяйте PORTING.md. Формат .hnmod не загружается современными клиентами Horizon.

Новая установка открывает штатный интерфейс Freesm Dark. В «Параметры → Внешний вид» выберите «Material You · Тёмная» или «Material You · Светлая». Все команды, панели и диалоги остаются в одном окне Freesm. Русский и английский выбираются по системе с возможностью ручной смены. Установщик для Windows x64 требует WebView2, проверяет SHA-256 архива и при обновлении сохраняет UserData. Перед обновлением закройте лаунчер.

Контентные моды и WebAssembly загружаются напрямую. После изменения набора нативных модов нажмите «Собрать Native». Horizon загрузит SDK и инструменты Rust. Моды и скрипты сборки запускаются с правами вашего пользователя. Разрешайте сборку только доверенным проектам. После успешной сборки используется клиент SDK с локальным сервисом Ely.by. Чтобы вернуть клиент со скинами, нажмите «Обычный клиент». Java-моды устанавливайте в отдельные сборки Java.

### Сборка для Windows

После установки Freesm в папку сборки выполните в PowerShell `scripts/Install-Horizon.ps1 -LauncherDirectory <папка-сборки>`. Скрипт загрузит Horizon Launcher 0.2.162 и Elyhorizon 1.1.1, сверит SHA-256 и распакует программы в папку runtime. Ссылки ниже ведут на исходный FreesmLauncher.

Для переноса JAR соберите `cargo build --locked --release -p horizon-port-pack-cli` из [Horizon](https://github.com/horizon-rust/horizon/tree/de1eaaee2cee4d66398e30b943aa5566715c198d) и положите `horizon-port-pack.exe` в `runtime/`. Соберите инструменты по [инструкции](../translator/README.md). Сборка установщика из чистой папки без личных данных (Rust GNU x64, MinGW, Python 3.10+) — `installer/Build-Setup.ps1 -Staging <HorizonPreview> -Output <dist>`.

## Скриншоты

<details>
  <summary>Показать</summary>

  <div align="center">
    <div style="display: grid; grid-template-columns: repeat(3, 1fr); gap: 10px;">
      <img src="assets/screenshots/home/base.webp" alt="Dark theme dashboard" width="512" />
      <img src="assets/screenshots/home/opacity.webp" alt="Dashboard with opacity" width="512" />
      <img src="assets/screenshots/home/mita.webp" alt="Mita catpack" width="512" />
      <img src="assets/screenshots/home/maxwell.webp" alt="Maxwell catpack" width="512" />
      <img src="assets/screenshots/settings/accounts.webp" alt="Accounts settings" width="512" />
      <img src="assets/screenshots/instance/add.webp" alt="Add instance" width="512" />
      <img src="assets/screenshots/instance/settings.webp" alt="Instance settings" width="512" />
      <img src="assets/screenshots/settings/theme.webp" alt="Theme settings" width="512" />
    </div>
  </div>

</details>

## Возможности

- Офлайн-аккаунт больше не требует наличия лицензии
- Возможность входа через [Ely.by](https://ely.by/). Скины будут показываться не только на серверах с плагином Ely.by, но и в синглплеере/на серверах без плагина
- Поддержка кастомных серверов авторизации
- Темная и светлая темы на основе [Fluent-Dark](https://github.com/PrismLauncher/Themes/tree/main/themes/Fluent-Dark) с цветами [catppuccin](https://catppuccin.com/)/[rosé pine](https://rosepinetheme.com/) и иконками [Microsoft Fluent](https://fluent2.microsoft.design/iconography)
- Поддержка анимированных GIF cat паков и image crop
- Поддержка автоматического копирования скриншотов из игры в буфер обмена без модов
- Анимированный эффект снегопада
- Выбор случайных никнеймов и иконок для сборок
- FLOSS
- ...все остальные фичи Prism Launcher'а

## Сравнение

| Feature                                           | Freesm Launcher | Shattered Prism | HMCL | Fjord   | PollyMC       | PineconeMC    | UltimMC | Prism-Cracked | Prism Launcher |
| ------------------------------------------------- | --------------- | --------------- | ---- | ------- | ------------- | ------------- | ------- | ------------- | -------------- |
| Офлайн-игра без аккаунта Microsoft                | ✅              | ✅              | ✅   | ❌      | ✅            | ✅            | ✅      | ✅            | ❌             |
| FTB сборки                                        | ✅              | ✅              | ❌   | ✅      | ✅            | ✅            | ❌      | ✅            | ✅             |
| Поддержка Ely.by                                  | ✅              | 🟨¹             | 🟨¹  | 🟨¹     | 🟨¹           | ✅            | 🟨¹     | ❌            | ❌             |
| Поддержка Authlib-injector                        | ✅              | ✅              | ✅   | ✅      | ✅            | ✅            | ❌²     | ❌²           | ❌²            |
| Анимированные Cat паки & кадрирование изображения | ✅              | ❌              | ❌   | ❌      | ❌            | ❌            | ❌      | ❌            | ❌             |
| Копирование скриншотов из игры в буфер обмена     | ✅              | ❌              | ❌   | ❌      | ❌            | ❌            | ❌      | ❌            | ❌             |
| Форк                                              | PrismLauncher   | FjordLauncher   | ❌   | PollyMC | PrismLauncher | PrismLauncher | MultiMC | PrismLauncher | PolyMC         |

¹ не использует официальные Ely.by authlib патчи

² можно изменить JVM аргумент `javaagent` так, чтобы он использовал Ваш файл `authlib-injector` как сервер авторизации

## Установка

### Стабильные версии

Скачайте Freesm Launcher с нашего [официального сайта](https://freesmlauncher.org/) или через страницу [GitHub Releases](https://github.com/FreesmTeam/FreesmLauncher/releases). Лаунчер доступен на **Linux, Windows и macOS**.

Для пользователей NixOS доступен [Flake](https://github.com/FreesmTeam/FreesmLauncher/tree/develop/nix).

### Нестабильные сборки

Имейте в виду, что эти сборки могут содержать ошибки и быть нестабильными. Мы не рекомендуем использовать их в большинстве случаев.

Доступные нестабильные сборки могут быть получены через:

- [GitHub Actions](https://github.com/FreesmTeam/FreesmLauncher/actions) (также включает сборки из pull-реквестов контрибьюторов).
- [nightly.link](https://nightly.link/FreesmTeam/FreesmLauncher/workflows/trigger_builds/develop) (ссылка всегда будет указывать на последнюю версию ветки `develop`).

Эти сборки содержат отладочную информацию, поэтому их размер будет относительно больше. Уже готовые нестабильные сборки доступны на **Linux, Windows и macOS**.

## Сообщество и поддержка

Если Вы нашли баг или хотите сделать какое-либо предложение, пожалуйста, откройте issue в [GitHub Issues](https://github.com/FreesmTeam/FreesmLauncher/issues). Pull-реквесты и любой вклад (code, docs, translations) приветствуются!

### Discord

[![Discord server](https://discordapp.com/api/guilds/1332079164341354506/widget.png?style=banner3)](https://freesmlauncher.org/discord)

### Telegram

[![Telegram News Group](https://img.shields.io/badge/dynamic/json?url=https%3A%2F%2Ffreesmlauncher.org%2Fapi%2Fbadges%2Ftelegram&query=%24.news&suffix=%20members&style=for-the-badge&label=News%20group&color=%23f5c2e7)](https://freesmlauncher.org/telegram)
[![Telegram Support Chat](https://img.shields.io/badge/dynamic/json?url=https%3A%2F%2Ffreesmlauncher.org%2Fapi%2Fbadges%2Ftelegram&query=%24.support&suffix=%20members&style=for-the-badge&label=Support&color=%23f5c2e7)](https://t.me/freesmsupport)

### Subreddit

[![r/FreesmLauncher](https://img.shields.io/reddit/subreddit-subscribers/freesmlauncher?style=for-the-badge&logo=reddit)](https://freesmlauncher.org/reddit)

## Переводы

Freesm Launcher использует переводы Prism Launcher'а на данный момент.

Переводы Prism Launcher хостятся на Weblate и вся информация об этом находится на https://github.com/PrismLauncher/Translations.

<!-- Freesm Launcher supports community translations via [Weblate](https://hosted.weblate.org/projects/freesmlauncher/). Help us translate or improve existing translations by visiting our [Weblate page](https://hosted.weblate.org/projects/freesmlauncher/) or our [GitHub Translations guide](https://github.com/FreesmTeam/Translations). -->

## Сборка

Если вы хотите собрать Freesm Launcher самостоятельно, следуйте [инструкциям сборки Prism Launcher](https://prismlauncher.org/wiki/development/build-instructions/).

## Прочее

<ul>
  <li>Мы <strong>НЕ</strong> связаны с командой <a href="https://prismlauncher.org">Prism Launcher</a>.</li>
  <li>Мы <strong>НЕ</strong> собираем вашу информацию. Не верите? Проверьте сами.</li>
  <li>Мы <strong>ПРЕДОСТАВЛЯЕМ</strong> возможность играть в Minecraft бесплатно.</li>
  <li>Мы <strong>ОТКРЫТЫ</strong> для коммитов от сообщества.</li>
</ul>

## Лицензия

[![GitHub](https://img.shields.io/github/license/freesmteam/freesmlauncher?style=for-the-badge)](https://github.com/freesmteam/freesmlauncher/blob/main/LICENSE)
