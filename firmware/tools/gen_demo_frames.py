"""The demo firmware's built-in frames, drawn by the service's own renderer.

    cd service && uv run python ../firmware/tools/gen_demo_frames.py

Writes src/demo/frames/*.bin (800x480, 100 bytes a row, 1 = black, as the service sends
them) and a PNG of each next to them in .pio/demo/ to look at. All data is made up.
"""

import dataclasses
import datetime as dt
from pathlib import Path

from tablo import builder, config
from tablo.ha import FakeHA
from tablo.model import ClassItem, Deadline, Grade, HourForecast, NewsItem, Tile, WeatherNow
from tablo.render import screen
from tablo.render.canvas import pack, unpack

FIRMWARE = Path(__file__).resolve().parents[1]
FRAMES = FIRMWARE / "src" / "demo" / "frames"
PREVIEW = FIRMWARE / ".pio" / "demo"
# The icons of buttons 1-8 as the panel has them now (set in HA, not in config.yaml):
# a press in the demo goes to HA too, so its tile should show what it switches.
ICONS = ("power", "hanger", "ceiling-light", "desk", "led-strip-variant", "lamp", "wifi", "refresh")


def forecast(hour: int, temps, icons) -> tuple[HourForecast, ...]:
    return tuple(HourForecast(hour=(hour + i) % 24, temp=t, icon=c) for i, (t, c) in enumerate(zip(temps, icons)))


def day(cfg, ha, today: dt.date):
    in_days = lambda n: today + dt.timedelta(days=n)  # noqa: E731
    return builder.build(
        dt.datetime.combine(today, dt.time(10, 0)), cfg, ha,
        weather=(WeatherNow(temp=-6, feels=-11, icon="snow"),
                 forecast(10, (-6, -5, -4, -4, -5, -6, -7, -8),
                          ("snow", "snow", "cloud", "cloud", "cloud", "snow", "moon", "moon"))),
        deadlines=(
            Deadline("Algorithms HW 7", in_days(1), "study", "hseapp"),
            Deadline("Project defense", in_days(2), "study", "ical"),
            Deadline("Physics lab report", in_days(4), "study", "mail"),
            Deadline("Buy New Year gifts", in_days(9), "personal", "ha"),
            Deadline("Exam: Calculus", in_days(12), "study", "ical"),
            Deadline("English essay", in_days(14), "study", "tg"),
        ),
        grades=(Grade("Algorithms HW 6", 9), Grade("Calc Test 3", 8.5), Grade("DM HW 5", 10, bonus=1),
                Grade("Physics Lab 2", 7), Grade("Algebra Quiz 4", 8), Grade("English Essay", 9)),
        news=(
            NewsItem("Project defenses start on Thursday, slides are due the day before", "mail"),
            NewsItem("Library is open until 22:00 during the exam weeks", "tg"),
            NewsItem("Calculus consultation moved to Friday 16:40, room R201", "tg"),
            NewsItem("Winter exam schedule is published", "mail"),
            NewsItem("New skating rink opened in the park next to the campus", "tg"),
        ),
        classes=(ClassItem(dt.time(9, 30), "Calculus", "D208"), ClassItem(dt.time(11, 10), "Algorithms", "R401"),
                 ClassItem(dt.time(13, 0), "Physics", "R306", mark="moved")),
        classes_label="today",
    )


def evening(cfg, ha, today: dt.date):
    in_days = lambda n: today + dt.timedelta(days=n)  # noqa: E731
    return builder.build(
        dt.datetime.combine(today, dt.time(19, 0)), cfg, ha,
        weather=(WeatherNow(temp=-9, feels=-14, icon="moon"),
                 forecast(19, (-9, -10, -10, -11, -12, -12, -13, -13),
                          ("moon", "moon", "cloud", "cloud", "snow", "snow", "snow", "cloud"))),
        deadlines=(
            Deadline("Project defense", in_days(1), "study", "ical"),
            Deadline("Physics lab report", in_days(3), "study", "mail"),
            Deadline("Buy New Year gifts", in_days(8), "personal", "ha"),
            Deadline("Exam: Calculus", in_days(11), "study", "ical"),
        ),
        grades=(Grade("Algorithms HW 7", 10), Grade("Algorithms HW 6", 9), Grade("Calc Test 3", 8.5),
                Grade("DM HW 5", 10, bonus=1), Grade("Physics Lab 2", 7), Grade("Algebra Quiz 4", 8)),
        news=(
            NewsItem("Defense order for tomorrow is in the course chat", "tg"),
            NewsItem("Dormitory: hot water is off on Wednesday morning", "mail"),
            NewsItem("Winter exam schedule is published", "mail"),
            NewsItem("Heavy snow expected overnight", "tg"),
        ),
        classes=(ClassItem(dt.time(11, 10), "Discrete Math", "D511"),
                 ClassItem(dt.time(13, 0), "Project defense", "R404"),
                 ClassItem(dt.time(16, 40), "English", "online", mark="optional")),
        classes_label="tomorrow",
    )


def main() -> None:
    cfg = config.load(FIRMWARE.parent / "service" / "config.yaml", local=False)
    cfg.demo.update({k: False for k in cfg.demo})  # the data here, not the service's stubs
    ha = FakeHA()
    # Every tile starts off: a press on the board inverts it into "on".
    for entity in ha.states:
        if entity.startswith(("light.", "switch.")):
            ha.states[entity] = "off"
    FRAMES.mkdir(parents=True, exist_ok=True)
    PREVIEW.mkdir(parents=True, exist_ok=True)
    today = dt.date(2026, 12, 15)  # the board's clock starts here without NTP
    for name, model in (("day", day(cfg, ha, today)), ("evening", evening(cfg, ha, today))):
        model = dataclasses.replace(model, tiles=tuple(Tile(icon=f"mdi:{i}", on=False) for i in ICONS))
        payload = pack(screen.render(model, cfg.display.font_mode).to_bw())
        (FRAMES / f"{name}.bin").write_bytes(payload)
        unpack(payload).save(PREVIEW / f"{name}.png")  # light theme, as the demo shows it
        print(f"{name}: {len(payload)} bytes")


if __name__ == "__main__":
    main()
