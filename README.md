<div align="center">

# Freesm Horizon

**Minecraft Java Edition и Horizon на Rust в одном лаунчере для Windows.**

[Скачать установщик](https://github.com/JustASocial/FreesmLauncher/releases/latest/download/Freesm-Horizon-x64-Setup.exe) · [Портативная версия](https://github.com/JustASocial/FreesmLauncher/releases/latest/download/Freesm-Horizon-x64.zip) · [Все релизы](https://github.com/JustASocial/FreesmLauncher/releases) · [English](README.en.md)

[![Windows x64](https://img.shields.io/badge/Windows-x64-22496d?style=flat-square)](https://github.com/JustASocial/FreesmLauncher/releases/latest)
[![Версия](https://img.shields.io/github/v/release/JustASocial/FreesmLauncher?label=release&color=375e51&style=flat-square)](https://github.com/JustASocial/FreesmLauncher/releases/latest)
[![GPL 3.0](https://img.shields.io/badge/license-GPL--3.0-51496b?style=flat-square)](LICENSE)

</div>

![Главное окно Freesm с двумя экземплярами Horizon и тёмной темой Material You](docs/screenshots/horizon/dark.png)

В этой версии [FreesmLauncher](https://github.com/FreesmTeam/FreesmLauncher) рядом с привычными Java-сборками можно создать отдельный экземпляр [Horizon](https://github.com/horizon-rust/horizon), выбрать версию игры и войти через Ely.by. У каждой сборки свои миры, настройки и моды.

## Что нового

| | Что доступно |
|---|---|
| **Java и Rust** | Два типа сборок в одном окне. В поставке есть Horizon 26.4.1 и Elyhorizon 26.3. |
| **Ely.by** | Скины classic и slim. На 26.4.1 лаунчер получает текстуру из публичного профиля и передаёт её игре. |
| **Контент** | Моды, шейдеры и ресурсы Horizon прямо в редакторе экземпляра. Поиск по названию, автору и ID. |
| **Material You** | Светлая и тёмная темы на выбор. При первом запуске открывается Freesm Dark. |
| **Загрузки** | Повторное использование проверенных файлов из кэшей Minecraft, PrismLauncher и FreesmLauncher. |

## Первый запуск

1. Установите [версию для Windows x64](https://github.com/JustASocial/FreesmLauncher/releases/latest) в отдельную папку. Для установщика нужен WebView2. Портативную версию распакуйте целиком и запустите `freesmlauncher.exe`.
2. В меню **Учётные записи** добавьте профиль Microsoft или Ely.by. Для подготовки ресурсов потребуется ваша копия Minecraft Java Edition и Java 25. Игровые файлы Mojang в поставку не входят.
3. Выберите готовый экземпляр или нажмите **Добавить экземпляр → Horizon · Rust**. Для стандартного клиента откройте **Minecraft · Java**.
4. Нажмите **Запустить**. При первом запуске подготовка ресурсов может занять несколько минут.

> Для игры с Ely.by сервер должен поддерживать эту систему авторизации. Realms и подписанный чат требуют Microsoft. Перед переносом мира между версиями сохраните резервную копию.

## Настройте свою сборку

<table>
<tr>
<td width="50%" valign="top">

**Версии и загрузчики**

<img src="docs/screenshots/horizon/new-instance.png" alt="Выбор Minecraft Java или Horizon Rust" width="100%">

Java и Horizon выбираются в одном диалоге. Доступность старых ночных сборок зависит от каталога Horizon.

</td>
<td width="50%" valign="top">

**Каталог Horizon**

<img src="docs/screenshots/horizon/catalog.png" alt="Поиск модов и открытая вкладка Horizon" width="100%">

Откройте **Изменить → Моды → Скачать → Horizon**. Для ресурсов и шейдеров используйте соответствующий раздел редактора.

</td>
</tr>
</table>

<details>
<summary><strong>Как установить моды и что умеет Translator</strong></summary>

Вкладки редактора показывают установленный контент. В окне загрузки доступны Modrinth, CurseForge и Horizon. Для CurseForge нужен ключ API.

- Контентные и WebAssembly-моды Horizon загружаются напрямую.
- Для нативных модов нажмите **Собрать Native**. Загружайте только доверенный код. Сборка выполняется с правами текущего пользователя.
- При импорте JAR лаунчер проверяет поддерживаемое содержимое. Частичный перенос требует подтверждения. Логика Java и зависимости автоматически в Rust не переводятся.

[Исходные изменения Translator и Elyhorizon](integrations/README.md) · [Инструменты Rust](translator/README.md)

</details>

<details>
<summary><strong>Как включить Material You</strong></summary>

Откройте **Параметры → Внешний вид → Тема** и выберите **Material You · Тёмная** или **Material You · Светлая**. Здесь же можно вернуть исходную тему. Выбор сохраняется в профиле.

![Настройки темы](docs/screenshots/horizon/appearance.png)

![Светлый вариант Material You](docs/screenshots/horizon/light.png)

</details>

## Скорость загрузки

На одном компьютере сравнили три парных запуска с одинаковыми файлами. В таблице приведены медианы. Фактическое время зависит от диска, соединения и содержимого кэша.

| Сценарий | Раньше | Сейчас | Ускорение |
|---|---:|---:|---:|
| 96 файлов с серверов Mojang | 1,805 с | 1,421 с | **1,27×** |
| 10 из 96 файлов найдены в другом кэше | 1,805 с | 1,280 с | **1,41×** |
| Все 96 файлов скопированы из проверенного кэша | 1,805 с | 0,631 с | **2,86×** |
| Проверка 5 404 уже установленных файлов | 0,610 с | 0,175 с | **3,50×** |

[Методика и все результаты](docs/Horizon-performance.md). Эти измерения относятся к ресурсам. FPS и время загрузки миров в этот тест не входили.

## Обновления

Установленная через Setup версия проверяет релизы этого форка. По умолчанию проверка проходит каждые шесть часов. После проверки SHA-256 новая версия устанавливается при выходе. Дождитесь окончания распаковки перед повторным запуском. Предыдущая установка остаётся в соседней папке, а `UserData` переносится в новую. Для ZIP скачайте обновление вручную.

[Синхронизация с Freesm](https://github.com/JustASocial/FreesmLauncher/actions/workflows/horizon-sync.yml) отслеживает стабильные релизы оригинала. Публикация зависит от успешного слияния, сборки и проверок. Если возник конфликт, текущая версия продолжает работать.

---

[Проверить SHA-256](https://github.com/JustASocial/FreesmLauncher/releases/latest/download/Horizon-SHA256.txt) · [Сборка из исходников](docs/README_ru.md) · [FreesmTeam](https://github.com/FreesmTeam/FreesmLauncher) · [Horizon](https://github.com/horizon-rust/horizon) · [Elyhorizon](https://github.com/kkerneldev/Elyhorizon) · [Лицензия](LICENSE)