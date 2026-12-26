"""Generate the ESP Buddy GSP scene for the 480x480 ESP-Mosaico panel.

The scene is the "large-type three-page" concept from docs/design: a fixed
header and pager footer around a three-page PageFlow (status / usage /
connection), plus full-screen waiting, pairing, approval and result layers.

Run this script after changing layout or copy. Keep object names stable:
app_buddy.c calls the generated setters by name.
"""

from __future__ import annotations

import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "components" / "app_buddy" / "ui" / "main.json"


# Palette: the same dark navy / blue-violet system as the first UI, with the
# five semantic accents used by the three-page concept. The background is a
# flat screen color (the follow-up request replaced the gradient + orbs).
SCREEN = "#0B0F17"
TEXT = "#F3F6FD"
MUTED = "#A7B3C8"
DIM = "#73829A"
LINE = "#2C3A52"
PANEL = "#141D2E"
PANEL_BORDER = "#2F3D56"
ACCENT = "#8EA7FF"
GREEN = "#64E4AC"
AMBER = "#F6C563"
BLUE = "#8EA7FF"
TRACK = "#202B40"
ALLOW_BG = "#5D7BFF"
ALLOW_PRESSED = "#4764E6"
DENY_BG = "#2A2028"
DENY_BORDER = "#7A4A52"
DENY_FG = "#FFB4AC"

LATIN = "fonts/DejaVuSans.ttf"
LATIN_BOLD = "fonts/DejaVuSans-Bold.ttf"
CJK = "fonts/SourceHanSansSC-Buddy.otf"
CJK_BOLD = "fonts/SourceHanSansSC-Buddy-Bold.otf"
CHARSET_UI = "fonts/charset_buddy.txt"
CHARSET_ASCII = "fonts/charset_ascii.txt"
ICON = "images/plugin-icon.svg"

DIGITS = "0123456789"
CLOCK_CHARSET = "0123456789:- "
PAGER_CHARSET = "0123456789/ "
STATE_CHARSET = "工作中空闲等待审批已离线"

PAGE_COUNT = 3
PAGE_STATUS = "page_status"
PAGE_USAGE = "page_usage"
PAGE_CONNECTION = "page_connection"

objects: list[dict] = []
_used_binds: set[str] = set()


def _bind(name: str) -> str:
    if name in _used_binds:
        raise ValueError(f"duplicate bind name: {name}")
    _used_binds.add(name)
    return name


def add(kind: str, parent, **fields) -> None:
    item = {"type": kind}
    if isinstance(parent, str):
        item["parent_name"] = parent
    else:
        item["parent"] = parent
    item.update(fields)
    objects.append(item)


def add_label(
    parent,
    name: str,
    x: int,
    y: int,
    w: int,
    h: int,
    text: str,
    size: int,
    fg: str,
    *,
    font: str | None = None,
    bind: str | None = None,
    dynamic: tuple[str, ...] = (),
    charset_file: str | None = None,
    font_charset: str | None = None,
    align: str | None = None,
    overflow: str | None = None,
    wrap: bool = False,
    hidden: bool = False,
    bg: str | None = None,
    radius: int | None = None,
    border: str | None = None,
    border_width: int | None = None,
) -> None:
    fields: dict = {
        "name": name,
        "x": x,
        "y": y,
        "w": w,
        "h": h,
        "text": text,
        "font_size": size,
        "fg_color": fg,
    }
    if font:
        fields["font"] = font
    if dynamic:
        fields["dynamic"] = list(dynamic)
        fields["bind"] = _bind(bind or f"{name}_bind")
    elif bind:
        fields["bind"] = _bind(bind)
    if charset_file:
        fields["font_charset_file"] = charset_file
    if font_charset:
        fields["font_charset"] = font_charset
    if align:
        fields["text_align"] = align
    if overflow:
        fields["overflow"] = overflow
    if wrap:
        fields["text_wrap"] = True
    if hidden:
        fields["hidden"] = True
    if bg:
        fields["bg_color"] = bg
    if radius is not None:
        fields["radius"] = radius
    if border:
        fields["border_color"] = border
    if border_width is not None:
        fields["border_width"] = border_width
    add("label", parent, **fields)


def add_box(
    name: str,
    x: int,
    y: int,
    w: int,
    h: int,
    bg: str,
    *,
    parent=-1,
    radius: int = 0,
    border: str | None = None,
    border_width: int = 1,
    gradient: str | None = None,
    gradient_dir: str | None = None,
    hidden: bool = False,
    dynamic_visible: bool = False,
    shadow: bool = False,
) -> None:
    fields: dict = {
        "name": name,
        "x": x,
        "y": y,
        "w": w,
        "h": h,
        "bg_color": bg,
        "radius": radius,
    }
    if border:
        fields["border_color"] = border
        fields["border_width"] = border_width
    if gradient:
        fields["bg_gradient"] = gradient
        fields["gradient_dir"] = gradient_dir or "vertical"
    if hidden:
        fields["hidden"] = True
    if dynamic_visible:
        fields["bind"] = _bind(f"{name}_vis")
        fields["dynamic"] = ["visible"]
    if shadow:
        fields["shadow_color"] = "#000000"
        fields["shadow_opacity"] = 110
        fields["shadow_offset_y"] = 5
        fields["shadow_spread"] = 2
        fields["shadow_radius"] = radius
    add("container", parent, **fields)


def add_button(
    parent,
    name: str,
    callback: str,
    x: int,
    y: int,
    w: int,
    h: int,
    text: str,
    bg: str,
    fg: str,
    *,
    font: str | None = None,
    font_size: int = 16,
    border: str | None = None,
    radius: int = 14,
    shadow: bool = False,
    pressed_color: str | None = None,
    hidden: bool = False,
    dynamic_visible: bool = False,
    font_charset: str | None = None,
) -> None:
    fields: dict = {
        "name": name,
        "callback": callback,
        "x": x,
        "y": y,
        "w": w,
        "h": h,
        "text": text,
        "font_size": font_size,
        "fg_color": fg,
        "bg_color": bg,
        "radius": radius,
    }
    if font:
        fields["font"] = font
    if border:
        fields["border_color"] = border
        fields["border_width"] = 1
    if shadow:
        fields["shadow_color"] = "#000000"
        fields["shadow_opacity"] = 100
        fields["shadow_offset_y"] = 4
        fields["shadow_spread"] = 1
        fields["shadow_radius"] = radius
    if pressed_color:
        fields["pressed_color"] = pressed_color
    if hidden:
        fields["hidden"] = True
    if dynamic_visible:
        fields["bind"] = _bind(f"{name}_vis")
        fields["dynamic"] = ["visible"]
    if font_charset:
        fields["font_charset"] = font_charset
    add("button", parent, **fields)


def add_image(parent, name: str, x: int, y: int, w: int, h: int, image: str) -> None:
    add("image", parent, name=name, x=x, y=y, w=w, h=h, image=image, fit="contain", svg_mode="raster")


def add_clock(parent, name: str, color: str, hidden: bool = False) -> None:
    add_label(
        parent,
        name,
        360,
        24,
        96,
        34,
        "--:--",
        27,
        color,
        font=LATIN_BOLD,
        dynamic=("text",),
        font_charset=CLOCK_CHARSET,
        align="right",
        hidden=hidden,
    )


def add_topbar_brand(
    parent,
    prefix: str,
    *,
    led_color: str = GREEN,
    icon: bool = True,
    brand: str = "ESP Buddy",
    brand_font: str = LATIN_BOLD,
    brand_size: int = 22,
    brand_y: int = 25,
    brand_h: int = 34,
    brand_w: int = 230,
) -> None:
    add_box(f"{prefix}_led", 24, 35, 8, 8, led_color, parent=parent, radius=4)
    x = 42
    if icon:
        add_image(parent, f"{prefix}_icon", 40, 24, 28, 28, ICON)
        x = 77
    add_label(
        parent,
        f"{prefix}_brand",
        x,
        brand_y,
        brand_w,
        brand_h,
        brand,
        brand_size,
        TEXT,
        font=brand_font,
    )


def add_chevron_box(parent, name: str, x: int, y: int, glyph: str, *, hidden: bool) -> None:
    add_box(
        name,
        x,
        y,
        42,
        42,
        "#141D2B",
        parent=parent,
        radius=13,
        border=LINE,
        border_width=1,
        hidden=hidden,
        dynamic_visible=True,
    )
    add_label(
        parent,
        f"{name}_glyph",
        x,
        y + 4,
        42,
        34,
        glyph,
        28,
        DIM,
        font=LATIN_BOLD,
        align="center",
    )


def build() -> dict:
    # ------------------------------------------------------------------ main
    add_box("main_layer", 0, 0, 480, 480, "#00000000", hidden=True, dynamic_visible=True)

    add_topbar_brand("main_layer", "main")
    add_label(
        "main_layer",
        "sim_badge",
        208,
        32,
        36,
        18,
        "SIM",
        10,
        "#1A1508",
        font=LATIN_BOLD,
        dynamic=("visible",),
        charset_file=CHARSET_ASCII,
        align="center",
        hidden=True,
        bg=AMBER,
        radius=9,
    )
    add_clock("main_layer", "main_clock", TEXT)
    # Device battery indicator in the top bar. Only one of the three labels is
    # visible at a time: normal percent, charging percent, or low-battery warning.
    add_label(
        "main_layer",
        "battery_value",
        252,
        27,
        96,
        30,
        "82%",
        18,
        MUTED,
        font=LATIN_BOLD,
        dynamic=("text", "visible"),
        font_charset=DIGITS + "%— ",
        align="right",
    )
    add_label(
        "main_layer",
        "battery_charging",
        242,
        29,
        106,
        26,
        "充电 82%",
        16,
        GREEN,
        font=CJK,
        dynamic=("text", "visible"),
        font_charset="充电%0123456789 ",
        align="right",
        hidden=True,
    )
    add_label(
        "main_layer",
        "battery_low",
        242,
        29,
        106,
        26,
        "低电 12%",
        16,
        "#FF9B93",
        font=CJK,
        dynamic=("text", "visible"),
        font_charset="低电%0123456789 ",
        align="right",
        hidden=True,
    )
    # Subtle pull affordance: drag down from the top edge to open Settings.
    add_box("settings_pull_handle", 216, 8, 48, 4, "#34445E", parent="main_layer", radius=2)

    add(
        "page_flow",
        "main_layer",
        name="pages",
        x=0,
        y=56,
        w=480,
        h=346,
        page_count=PAGE_COUNT,
        selected=0,
        axis="horizontal",
        cyclic=False,
        bar_height=0,
        enabled=True,
        pages=[PAGE_STATUS, PAGE_USAGE, PAGE_CONNECTION],
    )
    for index, page in enumerate((PAGE_STATUS, PAGE_USAGE, PAGE_CONNECTION)):
        add("layer", "pages", name=page, x=index * 480, y=0, w=480, h=346)

    # ---- 01 status page
    add_label(
        PAGE_STATUS,
        "state_working",
        22,
        14,
        436,
        100,
        "工作中",
        67,
        AMBER,
        font=CJK_BOLD,
        dynamic=("visible",),
        font_charset=STATE_CHARSET,
        hidden=True,
    )
    add_label(
        PAGE_STATUS,
        "state_idle",
        22,
        14,
        436,
        100,
        "空闲",
        67,
        GREEN,
        font=CJK_BOLD,
        dynamic=("visible",),
        font_charset=STATE_CHARSET,
        hidden=True,
    )
    add_label(
        PAGE_STATUS,
        "state_waiting",
        22,
        14,
        436,
        100,
        "等待审批",
        67,
        AMBER,
        font=CJK_BOLD,
        dynamic=("visible",),
        font_charset=STATE_CHARSET,
        hidden=True,
    )
    add_label(
        PAGE_STATUS,
        "state_standby",
        22,
        14,
        436,
        100,
        "已离线",
        67,
        DIM,
        font=CJK_BOLD,
        dynamic=("visible",),
        font_charset=STATE_CHARSET,
        hidden=True,
    )
    add_label(
        PAGE_STATUS,
        "message_value",
        24,
        112,
        432,
        86,
        "两个智能体正在处理你的请求，完成后会通知你。",
        24,
        "#E8EDF8",
        font=CJK,
        dynamic=("text",),
        charset_file=CHARSET_UI,
        overflow="ellipsis",
        wrap=True,
    )
    add_label(
        PAGE_STATUS,
        "count_sessions_value",
        24,
        208,
        60,
        38,
        "0",
        28,
        TEXT,
        font=LATIN_BOLD,
        dynamic=("text",),
        font_charset=DIGITS + "— ",
        overflow="ellipsis",
    )
    add_label(PAGE_STATUS, "count_sessions_label", 86, 218, 48, 24, "会话", 16, MUTED, font=CJK)
    add_label(
        PAGE_STATUS,
        "count_running_value",
        154,
        208,
        60,
        38,
        "0",
        28,
        GREEN,
        font=LATIN_BOLD,
        dynamic=("text",),
        font_charset=DIGITS + "— ",
        overflow="ellipsis",
    )
    add_label(PAGE_STATUS, "count_running_label", 216, 218, 56, 24, "运行中", 16, MUTED, font=CJK)
    add_label(
        PAGE_STATUS,
        "count_waiting_value",
        284,
        208,
        60,
        38,
        "0",
        28,
        AMBER,
        font=LATIN_BOLD,
        dynamic=("text",),
        font_charset=DIGITS + "— ",
        overflow="ellipsis",
    )
    add_label(PAGE_STATUS, "count_waiting_label", 346, 218, 56, 24, "待审批", 16, MUTED, font=CJK)
    add_label(
        PAGE_STATUS,
        "recent_tag",
        24,
        264,
        48,
        28,
        "最近",
        16,
        MUTED,
        font=CJK,
        align="center",
        bg="#131C2B",
        radius=8,
        border=LINE,
        border_width=1,
    )
    add_label(
        PAGE_STATUS,
        "entry_0",
        84,
        258,
        372,
        38,
        "暂无会话动态",
        24,
        "#DDE5F5",
        font=CJK,
        dynamic=("text",),
        charset_file=CHARSET_UI,
        overflow="ellipsis",
    )

    # ---- 02 usage page
    add_label(PAGE_USAGE, "usage_title", 24, 8, 120, 48, "用量", 31, TEXT, font=CJK_BOLD)
    add_label(PAGE_USAGE, "usage_caption", 96, 24, 120, 20, "USAGE", 13, DIM, font=LATIN_BOLD)
    add_label(PAGE_USAGE, "token_label", 24, 56, 220, 24, "累计 Token", 16, MUTED, font=CJK)
    add_label(
        PAGE_USAGE,
        "tokens_value",
        22,
        68,
        434,
        88,
        "0",
        68,
        TEXT,
        font=LATIN_BOLD,
        dynamic=("text",),
        font_charset=DIGITS + ".KMB— ",
        overflow="ellipsis",
    )
    add_box("usage_divider", 24, 164, 432, 1, LINE, parent=PAGE_USAGE)
    add_label(
        PAGE_USAGE,
        "usage_counts",
        24,
        170,
        432,
        38,
        "会话 0 · 运行中 0 · 待审批 0",
        24,
        "#C6D0E2",
        font=CJK,
        dynamic=("text",),
        charset_file=CHARSET_UI,
        overflow="ellipsis",
    )
    add_box(
        "context_card",
        24,
        214,
        432,
        120,
        PANEL,
        parent=PAGE_USAGE,
        radius=20,
        border=PANEL_BORDER,
        border_width=1,
    )
    add_label("context_card", "context_label", 18, 10, 220, 24, "上下文占用", 16, MUTED, font=CJK)
    add_label(
        "context_card",
        "context_pct",
        266,
        4,
        148,
        52,
        "0%",
        40,
        TEXT,
        font=LATIN_BOLD,
        dynamic=("text",),
        font_charset=DIGITS + "%— ",
        align="right",
        overflow="ellipsis",
    )
    add(
        "progress",
        "context_card",
        name="context_bar",
        x=18,
        y=53,
        w=396,
        h=10,
        min=0,
        max=100,
        value=0,
        bg_color=TRACK,
        fg_color="#8D9EFF",
        radius=5,
    )
    add_label("context_card", "context_used_label", 18, 72, 36, 24, "已用", 16, MUTED, font=CJK)
    add_label(
        "context_card",
        "context_used_value",
        56,
        69,
        110,
        30,
        "0",
        18,
        TEXT,
        font=LATIN_BOLD,
        dynamic=("text",),
        font_charset=DIGITS + ".KMB— ",
    )
    add_label("context_card", "context_window_label", 280, 72, 36, 24, "窗口", 16, MUTED, font=CJK)
    add_label(
        "context_card",
        "context_window_value",
        322,
        69,
        92,
        30,
        "0",
        18,
        TEXT,
        font=LATIN_BOLD,
        dynamic=("text",),
        font_charset=DIGITS + ".KMB— ",
        align="right",
    )

    # ---- 03 connection page
    add_label(PAGE_CONNECTION, "conn_title", 24, 8, 120, 48, "连接", 31, TEXT, font=CJK_BOLD)
    add_label(PAGE_CONNECTION, "conn_caption", 96, 24, 180, 20, "CONNECTION", 13, DIM, font=LATIN_BOLD)
    add_box("conn_led", 24, 80, 11, 11, GREEN, parent=PAGE_CONNECTION, radius=6)
    add_label(PAGE_CONNECTION, "conn_state", 48, 46, 330, 86, "已连接", 57, GREEN, font=CJK_BOLD)
    add_label(PAGE_CONNECTION, "conn_device", 48, 132, 340, 32, "DeepSeek-Mosaico", 22, TEXT, font=LATIN_BOLD)
    add_image(PAGE_CONNECTION, "conn_icon", 407, 62, 47, 47, ICON)
    add_box("conn_divider", 24, 180, 432, 1, LINE, parent=PAGE_CONNECTION)
    add_label(PAGE_CONNECTION, "bond_label", 24, 192, 200, 24, "配对", 16, MUTED, font=CJK)
    add_label(
        PAGE_CONNECTION,
        "bond_yes",
        24,
        212,
        200,
        38,
        "已绑定",
        24,
        GREEN,
        font=CJK,
        dynamic=("visible",),
        font_charset="已绑定未绑定",
        hidden=True,
    )
    add_label(
        PAGE_CONNECTION,
        "bond_no",
        24,
        212,
        200,
        38,
        "未绑定",
        24,
        AMBER,
        font=CJK,
        dynamic=("visible",),
        font_charset="已绑定未绑定",
        hidden=True,
    )
    add_label(PAGE_CONNECTION, "sync_label", 252, 192, 204, 24, "校时", 16, MUTED, font=CJK)
    add_label(
        PAGE_CONNECTION,
        "sync_yes",
        252,
        212,
        204,
        38,
        "已同步",
        24,
        GREEN,
        font=CJK,
        dynamic=("visible",),
        font_charset="已同步未同步",
        hidden=True,
    )
    add_label(
        PAGE_CONNECTION,
        "sync_no",
        252,
        212,
        204,
        38,
        "未同步",
        24,
        AMBER,
        font=CJK,
        dynamic=("visible",),
        font_charset="已同步未同步",
        hidden=True,
    )
    add_label(PAGE_CONNECTION, "transport_label", 24, 262, 200, 24, "传输", 16, MUTED, font=CJK)
    add_label(PAGE_CONNECTION, "transport_value", 24, 286, 210, 34, "BLE NUS · v2", 22, TEXT, font=LATIN_BOLD)
    add_label(PAGE_CONNECTION, "firmware_label", 252, 262, 204, 24, "固件", 16, MUTED, font=CJK)
    add_label(PAGE_CONNECTION, "firmware_value", 252, 286, 204, 34, "Buddy 1.4.0", 22, TEXT, font=LATIN_BOLD)

    # ---- fixed footer
    add_box("footer", 0, 402, 480, 78, "#00000000", parent="main_layer")
    add_box("footer_line", 24, 0, 432, 1, LINE, parent="footer")
    add_label("footer", "foot_usage_label", 24, 14, 36, 24, "用量", 16, MUTED, font=CJK)
    add_label(
        "footer",
        "foot_tokens_value",
        60,
        10,
        68,
        30,
        "0",
        18,
        TEXT,
        font=LATIN_BOLD,
        dynamic=("text",),
        font_charset=DIGITS + ".KMB— ",
    )
    add_label("footer", "foot_sep", 132, 14, 12, 24, "·", 16, DIM, font=CJK, align="center")
    add_label("footer", "foot_context_label", 148, 14, 54, 24, "上下文", 16, MUTED, font=CJK)
    add_label(
        "footer",
        "foot_context_value",
        202,
        10,
        80,
        30,
        "0%",
        18,
        TEXT,
        font=LATIN_BOLD,
        dynamic=("text",),
        font_charset=DIGITS + "%— ",
    )
    add_chevron_box("footer", "page_prev_off", 326, 8, "‹", hidden=False)
    add_button(
        "footer",
        "page_prev_btn",
        "page_prev",
        326,
        8,
        42,
        42,
        "‹",
        "#1A2437",
        "#E3EAF7",
        font=LATIN_BOLD,
        font_size=28,
        border="#34445E",
        radius=13,
        pressed_color="#243250",
        hidden=True,
        dynamic_visible=True,
        font_charset="‹›",
    )
    add_label(
        "footer",
        "page_indicator",
        372,
        17,
        38,
        24,
        "1 / 3",
        13,
        MUTED,
        font=LATIN_BOLD,
        dynamic=("text",),
        font_charset=PAGER_CHARSET,
        align="center",
    )
    add_button(
        "footer",
        "page_next_btn",
        "page_next",
        412,
        8,
        42,
        42,
        "›",
        "#1A2437",
        "#E3EAF7",
        font=LATIN_BOLD,
        font_size=28,
        border="#34445E",
        radius=13,
        pressed_color="#243250",
        hidden=True,
        dynamic_visible=True,
        font_charset="‹›",
    )
    add_chevron_box("footer", "page_next_off", 412, 8, "›", hidden=True)

    # --------------------------------------------------------------- settings
    # Top-edge Drawer: drag down from the main pages to open, drag up to close.
    # Children coordinates are relative to the drawer (full-screen sheet).
    add(
        "drawer",
        -1,
        name="settings_drawer",
        x=0,
        y=0,
        w=480,
        h=480,
        edge="top",
        open=False,
        bg_color=SCREEN,
        enabled=True,
    )
    add_box("settings_handle", 208, 14, 64, 5, "#3D4E68", parent="settings_drawer", radius=3)
    add_label("settings_drawer", "settings_title", 24, 28, 120, 48, "设置", 31, TEXT, font=CJK_BOLD)
    add_label("settings_drawer", "settings_caption", 96, 44, 120, 20, "SETTINGS", 13, DIM, font=LATIN_BOLD)
    add_label(
        "settings_drawer",
        "settings_close_hint",
        316,
        42,
        140,
        26,
        "上滑收起",
        16,
        MUTED,
        font=CJK,
        align="right",
    )
    add_box("settings_divider", 24, 92, 432, 1, LINE, parent="settings_drawer")
    add_label("settings_drawer", "brightness_label", 24, 108, 200, 32, "显示亮度", 22, TEXT, font=CJK)
    add_label(
        "settings_drawer",
        "brightness_value",
        336,
        104,
        120,
        36,
        "80%",
        24,
        TEXT,
        font=LATIN_BOLD,
        dynamic=("text",),
        font_charset=DIGITS + "% ",
        align="right",
    )
    add(
        "slider",
        "settings_drawer",
        name="brightness_slider",
        x=24,
        y=148,
        w=432,
        h=44,
        min=20,
        max=100,
        value=80,
        track_size=12,
        radius=21,
        bg_color=TRACK,
        fg_color=BLUE,
        knob_color=TEXT,
        events=[
            {"event": "value", "action": "call", "callback": "brightness_preview"},
            {"event": "release", "action": "call", "callback": "brightness_commit"},
        ],
    )
    add_label(
        "settings_drawer",
        "brightness_min",
        24,
        194,
        60,
        20,
        "20%",
        13,
        DIM,
        font=LATIN_BOLD,
        font_charset=DIGITS + "% ",
    )
    add_label(
        "settings_drawer",
        "brightness_max",
        396,
        194,
        60,
        20,
        "100%",
        13,
        DIM,
        font=LATIN_BOLD,
        font_charset=DIGITS + "% ",
        align="right",
    )
    add_box("settings_divider2", 24, 224, 432, 1, LINE, parent="settings_drawer")

    add_box(
        "haptic_card",
        24,
        236,
        432,
        84,
        PANEL,
        parent="settings_drawer",
        radius=18,
        border=PANEL_BORDER,
        border_width=1,
    )
    add_label("haptic_card", "haptic_label", 22, 12, 260, 30, "到达震动", 22, TEXT, font=CJK)
    add_label("haptic_card", "haptic_desc", 22, 46, 300, 24, "审批到达时两下短震", 16, MUTED, font=CJK)
    add(
        "toggle",
        "haptic_card",
        name="haptic_switch",
        x=336,
        y=22,
        w=76,
        h=40,
        checked=True,
        track_size=36,
        bg_color="#2A3850",
        fg_color=GREEN,
        knob_color=TEXT,
        events=[{"event": "click", "action": "call", "callback": "haptic_switch_changed"}],
    )

    add_box(
        "sound_card",
        24,
        330,
        432,
        84,
        PANEL,
        parent="settings_drawer",
        radius=18,
        border=PANEL_BORDER,
        border_width=1,
    )
    add_label("sound_card", "sound_label", 22, 12, 260, 30, "提示音", 22, TEXT, font=CJK)
    add_label("sound_card", "sound_desc", 22, 46, 300, 24, "审批到达时三连提示音", 16, MUTED, font=CJK)
    add(
        "toggle",
        "sound_card",
        name="sound_switch",
        x=336,
        y=22,
        w=76,
        h=40,
        checked=True,
        track_size=36,
        bg_color="#2A3850",
        fg_color=GREEN,
        knob_color=TEXT,
        events=[{"event": "click", "action": "call", "callback": "sound_switch_changed"}],
    )
    add_label(
        "settings_drawer",
        "settings_footer",
        24,
        436,
        432,
        24,
        "设置自动保存 · 上滑收起",
        16,
        DIM,
        font=CJK,
        align="center",
    )

    # ------------------------------------------------------------- waiting
    add_box("waiting_layer", 0, 0, 480, 480, "#00000000", hidden=False, dynamic_visible=True)
    add_topbar_brand("waiting_layer", "wait", led_color=DIM)
    add_clock("waiting_layer", "wait_clock", DIM)
    add_box(
        "wait_orb",
        173,
        74,
        134,
        134,
        "#19243F",
        parent="waiting_layer",
        radius=67,
        border="#334260",
        border_width=1,
    )
    add_image("waiting_layer", "wait_orb_icon", 206, 106, 68, 68, ICON)
    add_label(
        "waiting_layer",
        "wait_title",
        24,
        212,
        432,
        66,
        "等待连接",
        45,
        TEXT,
        font=CJK_BOLD,
        dynamic=("text",),
        font_charset="等待连接正在准备配对蓝牙不可用已",
        align="center",
    )
    add_label(
        "waiting_layer",
        "wait_hint",
        24,
        282,
        432,
        84,
        "打开 DeepSeek Harness 的 ESP Buddy，选择 DeepSeek-Mosaico。",
        24,
        "#D9E2F2",
        font=CJK,
        dynamic=("text",),
        charset_file=CHARSET_UI,
        align="center",
        overflow="ellipsis",
        wrap=True,
    )
    add_box(
        "wait_pill",
        165,
        390,
        150,
        38,
        "#141D2B",
        parent="waiting_layer",
        radius=19,
        border=LINE,
        border_width=1,
    )
    add_box("wait_pill_led", 14, 15, 8, 8, AMBER, parent="wait_pill", radius=4)
    add_label(
        "wait_pill",
        "wait_pill_text",
        28,
        7,
        112,
        24,
        "正在广播",
        16,
        MUTED,
        font=CJK,
        dynamic=("text",),
        font_charset="正在广播连接蓝牙不可用准备配对已 ",
    )

    # ------------------------------------------------------------- pairing
    add_box("pairing_layer", 0, 0, 480, 480, "#00000000", hidden=True, dynamic_visible=True)
    add_topbar_brand("pairing_layer", "pair", led_color=AMBER)
    add_clock("pairing_layer", "pair_clock", TEXT)
    add_label("pairing_layer", "pair_eyebrow", 24, 92, 432, 24, "配对中", 16, AMBER, font=CJK, align="center")
    add_label("pairing_layer", "pair_title", 24, 114, 432, 48, "确认配对码", 31, TEXT, font=CJK_BOLD, align="center")
    add_box(
        "passkey_card",
        24,
        166,
        432,
        148,
        PANEL,
        parent="pairing_layer",
        radius=25,
        border="#3C4D6E",
        border_width=1,
    )
    add_label(
        "passkey_card",
        "passkey_value",
        0,
        22,
        432,
        106,
        "000 000",
        81,
        TEXT,
        font=LATIN_BOLD,
        dynamic=("text",),
        font_charset=DIGITS + " ",
        align="center",
    )
    add_label(
        "pairing_layer",
        "pair_hint",
        24,
        332,
        432,
        84,
        "在电脑的蓝牙配对提示中，\n确认是同一个六位号码。",
        24,
        "#D9E2F2",
        font=CJK,
        dynamic=("text",),
        charset_file=CHARSET_UI,
        align="center",
        overflow="ellipsis",
        wrap=True,
    )
    add_label(
        "pairing_layer",
        "pair_device",
        24,
        426,
        432,
        34,
        "DeepSeek-Mosaico · 设备名",
        24,
        MUTED,
        font=CJK,
        align="center",
    )

    # ------------------------------------------------------------- approval
    add_box("prompt_layer", 0, 0, 480, 480, "#00000000", hidden=True, dynamic_visible=True)
    add_topbar_brand(
        "prompt_layer",
        "prompt",
        led_color=AMBER,
        icon=False,
        brand="需要你的审批",
        brand_font=CJK_BOLD,
        brand_size=26,
        brand_y=26,
        brand_h=42,
    )
    add_clock("prompt_layer", "prompt_clock", TEXT)
    add_label("prompt_layer", "prompt_eyebrow", 24, 84, 200, 24, "工具", 16, DIM, font=CJK)
    add_label(
        "prompt_layer",
        "prompt_tool",
        24,
        102,
        432,
        56,
        "shell",
        40,
        TEXT,
        font=LATIN_BOLD,
        dynamic=("text",),
        charset_file=CHARSET_ASCII,
        overflow="ellipsis",
    )
    add_label(
        "prompt_layer",
        "prompt_body",
        24,
        166,
        432,
        176,
        "允许本次操作使用 workspace-write 权限：需要在 D:\\esp-mosaico-buddy-test 下写入指定的 "
        "deny-test-2.txt 测试文件，请批准这次操作。",
        24,
        "#E8EDF8",
        font=CJK,
        dynamic=("text",),
        charset_file=CHARSET_UI,
        overflow="ellipsis",
        wrap=True,
    )
    add_label(
        "prompt_layer", "approval_note", 24, 352, 432, 24, "选择后会立即发送到电脑", 16, DIM, font=CJK, align="center"
    )
    add_button(
        "prompt_layer",
        "allow_button",
        "allow_once",
        24,
        384,
        210,
        76,
        "允许一次",
        ALLOW_BG,
        "#FFFFFF",
        font=CJK_BOLD,
        font_size=26,
        radius=19,
        pressed_color=ALLOW_PRESSED,
    )
    add_button(
        "prompt_layer",
        "deny_button",
        "deny_once",
        246,
        384,
        210,
        76,
        "拒绝",
        DENY_BG,
        DENY_FG,
        font=CJK_BOLD,
        font_size=26,
        border=DENY_BORDER,
        radius=19,
        pressed_color="#3B2B33",
    )

    # --------------------------------------------------------------- result
    add_box("result_layer", 0, 0, 480, 480, "#00000000", hidden=True, dynamic_visible=True)
    add_topbar_brand("result_layer", "result", led_color=GREEN)
    add_clock("result_layer", "result_clock", TEXT)
    add_box(
        "result_ring_allow",
        177,
        142,
        126,
        126,
        "#64E4AC1C",
        parent="result_layer",
        radius=63,
        border="#64E4AC55",
        border_width=2,
        hidden=True,
        dynamic_visible=True,
    )
    add_label("result_ring_allow", "result_check", 0, 26, 126, 78, "✓", 54, GREEN, font=LATIN, align="center")
    add_box(
        "result_ring_deny",
        177,
        142,
        126,
        126,
        "#FF9B9314",
        parent="result_layer",
        radius=63,
        border="#FF9B9355",
        border_width=2,
        hidden=True,
        dynamic_visible=True,
    )
    add_label("result_ring_deny", "result_cross", 0, 28, 126, 78, "✕", 50, "#FF9B93", font=LATIN, align="center")
    add_label(
        "result_layer",
        "result_title",
        24,
        286,
        432,
        68,
        "已允许一次",
        45,
        TEXT,
        font=CJK_BOLD,
        dynamic=("text",),
        font_charset="已允许一次拒绝",
        align="center",
    )
    add_label("result_layer", "result_sub", 24, 358, 432, 36, "选择已发送到电脑", 24, MUTED, font=CJK, align="center")
    add_label("result_layer", "result_note", 24, 414, 432, 24, "即将返回…", 16, DIM, font=CJK, align="center")

    # --------------------------------------------------------------- sleep
    # Topmost pure-black layer shown by the AI key. All interactive layers are
    # hidden by the controller while this is visible, so touch cannot reach the
    # prompt underneath; BLE/IMU/feedback keep running.
    add_box("sleep_layer", 0, 0, 480, 480, "#000000", hidden=True, dynamic_visible=True)
    add_label(
        "sleep_layer",
        "sleep_hint",
        24,
        420,
        432,
        28,
        "按 AI 键点亮",
        16,
        "#3F506A",
        font=CJK,
        align="center",
    )

    return {
        "screen": "buddy",
        "w": 480,
        "h": 480,
        "screen_bg": SCREEN,
        "font": LATIN,
        "default_font_size": 16,
        "swipe": False,
        "objects": objects,
    }


def _check_charset(scene: dict) -> None:
    """Fail early if a new UI string needs a glyph missing from the CJK fonts."""
    charset = (ROOT / "components" / "app_buddy" / "ui" / "fonts" / "charset_buddy.txt").read_text(encoding="utf-8")
    missing: dict[str, set[str]] = {}
    for obj in scene["objects"]:
        if obj.get("type") != "label":
            continue
        font = obj.get("font", "")
        for field in ("text",):
            for char in obj.get(field, ""):
                if "\u4e00" <= char <= "\u9fff" and char not in charset:
                    missing.setdefault(font.split("/")[-1], set()).add(char)
    if missing:
        raise SystemExit("missing CJK glyphs in charset_buddy.txt: " + repr(missing))


def main() -> None:
    scene = build()
    _check_charset(scene)
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(json.dumps(scene, ensure_ascii=False, indent=2) + "\n", encoding="utf-8", newline="\n")
    print(f"wrote {OUT} with {len(scene['objects'])} objects")


if __name__ == "__main__":
    main()
