#!/usr/bin/env python3

"""
Every text field the config pages save lands in a fixed buffer on the board.

A field the buffer cannot hold, with its terminator, must be refused and change
nothing: the pages used to copy as many bytes as the browser sent, which ran a
long value past its buffer into whatever the struct kept beside it — on one page
that was the gpio service's blinker pointers, and the next tick dereferenced
them. Each test posts the page back exactly as it read it, with one field made
too long, and expects the page to read back unchanged and the board to still be
answering.

The refusals change nothing, so they are safe on a board. The boundary tests,
which save a value one short of full, and anything on the wifi page, which
would take a board off the network, run only against the host process.
"""

from .registry import test, Skip
from .test_mqtt import read_form, write_form, GENERAL, LWT, PUBSUB
from ..driver.host_shell import HostShell

# past every buffer these pages copy into; the largest is the 500 byte mqtt password
OVERSIZE = "x" * 600

OTA = "/ota-config"
EMAIL = "/email-config"
WIFI = "/wifi-config"
GPIO_SERVER = "/gpio-server"
IOT = "/device-register-config"

WIFI_NAME_TEXT = 33  # WIFI_SSID_BUF_SIZE
WIFI_PASS_TEXT = 65  # WIFI_PASSWORD_BUF_SIZE
EMAIL_TEXT = 50
IP_TEXT = 20
IOT_ID_TEXT = 100
IOT_HOST_TEXT = 50


def page_or_skip(portal, path):
    if 404 == portal.get(path).status:
        raise Skip("%s is not in this build" % path)


def on_host(t):
    return isinstance(t.shell, HostShell)


def refuses_each(t, path, names):
    """Posts the page with each named field made too long, one at a time."""
    portal = t.portal()
    page_or_skip(portal, path)
    before = read_form(portal, path)

    for name in names:
        if name not in before:
            raise AssertionError("%s carries no %r field: %r" % (path, name, sorted(before)))

        fields = dict(before)
        fields[name] = OVERSIZE
        write_form(portal, path, fields)

        after = read_form(portal, path)
        if after != before:
            changed = dict((k, after.get(k)) for k in before if after.get(k) != before.get(k))
            raise AssertionError("a %d byte %s on %s was taken: %r" % (len(OVERSIZE), name, path, changed))

        if 200 != portal.get(path).status:
            raise AssertionError("the board stopped answering after a long %s on %s" % (name, path))


def boundary(t, path, name, width):
    """
    A value one short of the buffer is saved whole; one that fills it, leaving
    no room for the terminator, is refused.
    """
    if not on_host(t):
        raise Skip("saves a setting, so it runs against the host process only")

    # a saved wifi page ends the browser's session, so every read after a save
    # logs in again rather than reusing the cookie the save retired
    portal = t.portal()
    page_or_skip(portal, path)
    before = read_form(portal, path)
    try:
        fits = dict(before)
        fits[name] = "f" * (width - 1)
        write_form(portal, path, fits)
        saved = read_form(t.portal(), path).get(name)
        if saved != fits[name]:
            raise AssertionError("a %d byte %s came back %r" % (width - 1, name, saved))

        full = dict(fits)
        full[name] = "g" * width
        write_form(t.portal(), path, full)
        kept = read_form(t.portal(), path).get(name)
        if kept != fits[name]:
            raise AssertionError("a %d byte %s, with no room for its terminator, came back %r"
                                 % (width, name, kept))
    finally:
        write_form(t.portal(), path, before)


@test("the ota page refuses a host it cannot hold")
def ota_refuses_long_fields(t):
    refuses_each(t, OTA, ("hst",))


@test("the mqtt connection page refuses a field it cannot hold")
def mqtt_general_refuses_long_fields(t):
    refuses_each(t, GENERAL, ("hst", "clid", "usrn", "pswd"))


@test("the mqtt will page refuses a field it cannot hold")
def mqtt_lwt_refuses_long_fields(t):
    refuses_each(t, LWT, ("wtpc", "wmsg"))


@test("the mqtt topics page refuses a topic it cannot hold")
def mqtt_pubsub_refuses_long_fields(t):
    refuses_each(t, PUBSUB, ("ptpc0", "stpc0"))


@test("the email page refuses a field it cannot hold")
def email_refuses_long_fields(t):
    refuses_each(t, EMAIL, ("ml_dmn", "ml_srvr", "ml_usr", "ml_psw", "ml_frm", "ml_frnm", "ml_to", "ml_sub"))


@test("the gpio server page refuses a host it cannot hold")
def gpio_server_refuses_long_fields(t):
    refuses_each(t, GPIO_SERVER, ("hst",))


@test("the wifi page refuses a name, password or address it cannot hold")
def wifi_refuses_long_fields(t):
    if not on_host(t):
        raise Skip("the wifi page takes a board off the network, so it runs against the host process only")
    refuses_each(t, WIFI, ("sta_ssid", "sta_pswd", "sta_lip", "sta_gip", "sta_sip",
                           "ap_ssid", "ap_pswd", "ap_lip", "ap_gip", "ap_sip"))


def wifi_refusal_says(t, field, value, expect):
    """Posts the wifi page with one field changed and checks the reply names the limits."""
    if not on_host(t):
        raise Skip("the wifi page takes a board off the network, so it runs against the host process only")
    portal = t.portal()
    page_or_skip(portal, WIFI)
    before = read_form(portal, WIFI)
    fields = dict(before)
    fields[field] = value
    body = write_form(portal, WIFI, fields).body
    if "Config saved" in body:
        raise AssertionError("a %d byte %s was reported saved" % (len(value), field))
    for text in expect:
        if text not in body:
            raise AssertionError("the refusal of a %d byte %s does not say %r" % (len(value), field, text))
    if read_form(t.portal(), WIFI) != before:
        raise AssertionError("a refused %s changed the page" % field)


WIFI_LIMITS = ("Not saved", "4 to %d characters" % (WIFI_NAME_TEXT - 1), "password up to %d" % (WIFI_PASS_TEXT - 1),
               "address up to %d" % (IP_TEXT - 1))


@test("a wifi name too long for its buffer is refused with the limits in the reply")
def wifi_long_name_says_limits(t):
    wifi_refusal_says(t, "sta_ssid", "n" * WIFI_NAME_TEXT, WIFI_LIMITS)


@test("a wifi name shorter than the least it takes is refused with the limits in the reply")
def wifi_short_name_says_limits(t):
    wifi_refusal_says(t, "sta_ssid", "abc", WIFI_LIMITS)


@test("a wifi password too long for its buffer is refused with the limits in the reply")
def wifi_long_password_says_limits(t):
    wifi_refusal_says(t, "sta_pswd", "p" * WIFI_PASS_TEXT, WIFI_LIMITS)


@test("an access point name far past its buffer is refused with the limits in the reply")
def wifi_long_ap_name_says_limits(t):
    wifi_refusal_says(t, "ap_ssid", OVERSIZE, WIFI_LIMITS)


@test("a wifi address too long for its buffer is refused with the limits in the reply")
def wifi_long_address_says_limits(t):
    wifi_refusal_says(t, "sta_gip", "1" * IP_TEXT, WIFI_LIMITS)


@test("a wifi name that fills its buffer is refused and one short of it is saved")
def wifi_name_boundary(t):
    boundary(t, WIFI, "sta_ssid", WIFI_NAME_TEXT)


WIFI_CONF = "/etc/wifi/wifi.conf"


def wifi_conf(t, key):
    """A value the wifi config file holds, which carries the first station and the access point."""
    out = t.run("cat %s" % WIFI_CONF)
    if "CmdErr" in out or "Failed" in out:
        raise Skip("this build has no %s" % WIFI_CONF)
    for line in out.splitlines():
        parts = line.strip().split(None, 1)
        if parts and parts[0] == key:
            return parts[1].strip() if len(parts) > 1 else ""
    return ""


@test("a wifi password that fills its buffer is refused and one short of it is saved")
def wifi_password_boundary(t):
    if not on_host(t):
        raise Skip("saves a setting, so it runs against the host process only")
    portal = t.portal()
    page_or_skip(portal, WIFI)
    before = read_form(portal, WIFI)
    password = wifi_conf(t, "sta_password")
    try:
        fits = dict(before)
        fits["sta_pswd"] = "f" * (WIFI_PASS_TEXT - 1)
        write_form(portal, WIFI, fits)
        saved = wifi_conf(t, "sta_password")
        if saved != fits["sta_pswd"]:
            raise AssertionError("a %d byte sta_pswd was saved as %r" % (WIFI_PASS_TEXT - 1, saved))

        full = dict(before)
        full["sta_pswd"] = "g" * WIFI_PASS_TEXT
        write_form(t.portal(), WIFI, full)
        kept = wifi_conf(t, "sta_password")
        if kept != fits["sta_pswd"]:
            raise AssertionError("a %d byte sta_pswd, with no room for its terminator, was saved as %r"
                                 % (WIFI_PASS_TEXT, kept))
    finally:
        restored = dict(before)
        restored["sta_pswd"] = password
        write_form(t.portal(), WIFI, restored)


@test("an email field that fills its buffer is refused and one short of it is saved")
def email_field_boundary(t):
    boundary(t, EMAIL, "ml_dmn", EMAIL_TEXT)


@test("the device registration page refuses an id or host it cannot hold")
def iot_refuses_long_fields(t):
    portal = t.portal()
    page_or_skip(portal, IOT)

    answer = portal.post(IOT, {"csrf": portal.csrf(IOT), "duid": OVERSIZE, "dhst": "iot.example.com"})
    if "too long" not in answer.body:
        raise AssertionError("a %d byte device id was not refused: %r" % (len(OVERSIZE), answer.body[:200]))

    answer = portal.post(IOT, {"csrf": portal.csrf(IOT), "duid": "id", "dhst": OVERSIZE})
    if "too long" not in answer.body:
        raise AssertionError("a %d byte host was not refused: %r" % (len(OVERSIZE), answer.body[:200]))


def iot_refusal_says(t, duid, host, expect, unexpected):
    portal = t.portal()
    page_or_skip(portal, IOT)
    before = read_form(portal, IOT)
    body = portal.post(IOT, {"csrf": portal.csrf(IOT), "duid": duid, "dhst": host}).body
    if '"status":false' not in body:
        raise AssertionError("a %d byte id and %d byte host were not refused: %r" % (len(duid), len(host), body[:200]))
    if expect not in body:
        raise AssertionError("the refusal does not say %r: %r" % (expect, body[:200]))
    if unexpected in body:
        raise AssertionError("the refusal names the field that fits, %r: %r" % (unexpected, body[:200]))
    if read_form(t.portal(), IOT) != before:
        raise AssertionError("a refused registration changed the page")


IOT_ID_LIMIT = "Device id is too long: up to %d characters" % (IOT_ID_TEXT - 1)
IOT_HOST_LIMIT = "Registry host is too long: up to %d characters" % (IOT_HOST_TEXT - 1)


@test("a device id that fills its buffer is refused with its limit in the reply")
def iot_full_id_says_limit(t):
    iot_refusal_says(t, "i" * IOT_ID_TEXT, "iot.example.com", IOT_ID_LIMIT, "Registry host")


@test("a registry host that fills its buffer is refused with its limit in the reply")
def iot_full_host_says_limit(t):
    iot_refusal_says(t, "id", "h" * IOT_HOST_TEXT, IOT_HOST_LIMIT, "Device id")


@test("a device id and host both too long are refused naming the id first")
def iot_both_long_says_id_limit(t):
    iot_refusal_says(t, OVERSIZE, OVERSIZE, IOT_ID_LIMIT, "Registry host")


# ------------------------------------------------------------- wifi stations

STATION_ROWS = 3


def kept_stations(t):
    """The stations net liststa names, in the order they are tried."""
    names = []
    for line in t.run("net liststa").splitlines():
        parts = line.strip().split("  ")
        if len(parts) >= 2 and parts[0].isdigit():
            names.append(parts[1].strip())
    return names


class StationsKept(object):
    """The wifi page and the station list, put back the way they were afterwards."""

    def __init__(self, t):
        if not on_host(t):
            raise Skip("the wifi page takes a board off the network, so it runs against the host process only")
        self.t = t
        self.portal = t.portal()
        page_or_skip(self.portal, WIFI)
        self.saved = read_form(self.portal, WIFI)
        self.stations = kept_stations(t)
        self.first = wifi_conf(t, "sta_ssid")
        self.password = wifi_conf(t, "sta_password")
        self.ap_password = wifi_conf(t, "ap_password")

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        restored = dict(self.saved)
        restored["sta_ssid"] = self.first
        restored["sta_pswd"] = self.password
        restored["ap_pswd"] = self.ap_password
        if self.password:
            restored.pop("sta_open", None)
        write_form(self.t.portal(), WIFI, restored)
        for name in kept_stations(self.t):
            if name not in self.stations:
                self.t.run('net delsta,"%s"' % name)
        return False


@test("the wifi page shows a name, password and priority row for every station slot", needs=("net",))
def wifi_page_station_rows(t):
    with StationsKept(t) as kept:
        form = read_form(kept.portal, WIFI)
        for suffix in [""] + [str(n) for n in range(2, STATION_ROWS + 1)]:
            for field in ("sta_ssid", "sta_pswd", "sta_prio"):
                if field + suffix not in form:
                    raise AssertionError("the wifi page has no %s%s field: %r" % (field, suffix, sorted(form)))


@test("saving the wifi page keeps the stations it was not asked to change", needs=("net",))
def wifi_page_keeps_other_stations(t):
    with StationsKept(t) as kept:
        t.run("net connsta,kept-two,kept-two-pass")
        before = kept_stations(t)
        if "kept-two" not in before:
            raise AssertionError("net connsta did not keep a second station: %r" % before)

        write_form(t.portal(), WIFI, read_form(t.portal(), WIFI))

        after = kept_stations(t)
        if after != before:
            raise AssertionError("saving the wifi page changed the stations from %r to %r" % (before, after))


@test("a station typed into an empty row of the wifi page is kept", needs=("net",))
def wifi_page_adds_station(t):
    with StationsKept(t) as kept:
        form = read_form(t.portal(), WIFI)
        empty = next((s for s in [str(n) for n in range(2, STATION_ROWS + 1)] if not form.get("sta_ssid" + s)), None)
        if empty is None:
            raise Skip("every station row is taken")
        form["sta_ssid" + empty] = "page-added"
        form["sta_pswd" + empty] = "page-added-pass"
        form["sta_prio" + empty] = str(STATION_ROWS)
        body = write_form(t.portal(), WIFI, form).body
        if "Config saved" not in body:
            raise AssertionError("adding a station in row %s was not saved: %r" % (empty, body[-300:]))
        if "page-added" not in kept_stations(t):
            raise AssertionError("the station typed into row %s is not kept: %r" % (empty, kept_stations(t)))


@test("clearing a station row's name on the wifi page drops that station", needs=("net",))
def wifi_page_clears_station(t):
    with StationsKept(t) as kept:
        t.run("net connsta,page-dropped,page-dropped-pass")
        form = read_form(t.portal(), WIFI)
        row = next((s for s in [str(n) for n in range(2, STATION_ROWS + 1)] if form.get("sta_ssid" + s) == "page-dropped"), None)
        if row is None:
            raise AssertionError("the wifi page does not show the station net connsta kept: %r" % form)
        form["sta_ssid" + row] = ""
        form["sta_pswd" + row] = ""
        write_form(t.portal(), WIFI, form)
        if "page-dropped" in kept_stations(t):
            raise AssertionError("clearing row %s did not drop its station: %r" % (row, kept_stations(t)))


@test("the priorities set on the wifi page decide the order stations are tried in", needs=("net",))
def wifi_page_orders_stations(t):
    with StationsKept(t) as kept:
        t.run("net connsta,order-b,order-b-pass")
        form = read_form(t.portal(), WIFI)
        row = next((s for s in [str(n) for n in range(2, STATION_ROWS + 1)] if form.get("sta_ssid" + s) == "order-b"), None)
        if row is None:
            raise AssertionError("the wifi page does not show order-b: %r" % form)
        form["sta_prio" + row] = "1"
        form["sta_prio"] = "2"
        write_form(t.portal(), WIFI, form)
        order = kept_stations(t)
        if not order or order[0] != "order-b":
            raise AssertionError("order-b was given priority 1 but the order is %r" % order)


@test("a station row with a name too long for its buffer is refused with the limits in the reply", needs=("net",))
def wifi_page_refuses_long_station(t):
    with StationsKept(t) as kept:
        before = kept_stations(t)
        form = read_form(t.portal(), WIFI)
        form["sta_ssid" + str(STATION_ROWS)] = "n" * WIFI_NAME_TEXT
        form["sta_pswd" + str(STATION_ROWS)] = "pw"
        body = write_form(t.portal(), WIFI, form).body
        if "Not saved" not in body:
            raise AssertionError("a %d byte station name was not refused: %r" % (WIFI_NAME_TEXT, body[-300:]))
        if kept_stations(t) != before:
            raise AssertionError("a refused station row changed the stations: %r" % kept_stations(t))


@test("a wifi page whose first row is empty is saved while another station is kept", needs=("net",))
def wifi_page_first_row_empty(t):
    with StationsKept(t) as kept:
        first = kept_stations(t)[0] if kept_stations(t) else None
        t.run("net connsta,second-left,second-left-pass")
        if first:
            t.run('net delsta,"%s"' % first)
        form = read_form(t.portal(), WIFI)
        if form.get("sta_ssid"):
            raise Skip("the first row still holds a station")
        body = write_form(t.portal(), WIFI, form).body
        if "Config saved" not in body:
            raise AssertionError("a page with an empty first row was refused: %r" % body[-300:])
        if "second-left" not in kept_stations(t):
            raise AssertionError("the kept station was lost: %r" % kept_stations(t))
        if first:
            t.run('net connsta,"%s",%s' % (first, kept.password))


@test("a wifi page that would leave no station at all is refused", needs=("net",))
def wifi_page_refuses_no_station(t):
    with StationsKept(t) as kept:
        before = kept_stations(t)
        form = read_form(t.portal(), WIFI)
        for suffix in [""] + [str(n) for n in range(2, STATION_ROWS + 1)]:
            form["sta_ssid" + suffix] = ""
            form["sta_pswd" + suffix] = ""
        body = write_form(t.portal(), WIFI, form).body
        if "Not saved" not in body:
            raise AssertionError("a page with every station row empty was saved: %r" % body[-300:])
        if kept_stations(t) != before:
            raise AssertionError("a refused page changed the stations: %r -> %r" % (before, kept_stations(t)))


PASSWORD_FIELDS = tuple(["sta_pswd"] + ["sta_pswd%d" % n for n in range(2, STATION_ROWS + 1)] + ["ap_pswd"])


@test("the wifi page never writes a saved station or access point password into the page")
def wifi_page_hides_passwords(t):
    portal = t.portal()
    page_or_skip(portal, WIFI)
    if on_host(t):
        with StationsKept(t):
            known_passwords(t)
            passwords_not_shown(read_form(t.portal(), WIFI))
    else:
        passwords_not_shown(read_form(portal, WIFI))


def passwords_not_shown(form):
    shown = dict((name, form[name]) for name in PASSWORD_FIELDS if form.get(name))
    if shown:
        raise AssertionError("the wifi page carries saved passwords in %s" % sorted(shown))
    for name in PASSWORD_FIELDS:
        if name not in form:
            raise AssertionError("the wifi page has no %s field to type a new password into: %r" % (name, sorted(form)))


def known_passwords(t):
    """Types a known password for the first station and the access point, so a test starts from saved ones."""
    form = read_form(t.portal(), WIFI)
    form.pop("sta_open", None)
    form["sta_pswd"] = "known-station-pass"
    form["ap_pswd"] = "known-ap-pass"
    write_form(t.portal(), WIFI, form)
    if wifi_conf(t, "sta_password") != "known-station-pass" or wifi_conf(t, "ap_password") != "known-ap-pass":
        raise AssertionError("the typed passwords were not saved: %r %r"
                             % (wifi_conf(t, "sta_password"), wifi_conf(t, "ap_password")))


@test("saving the wifi page with its password fields left empty keeps every saved password", needs=("net",))
def wifi_page_empty_keeps_passwords(t):
    with StationsKept(t):
        known_passwords(t)
        body = write_form(t.portal(), WIFI, read_form(t.portal(), WIFI)).body
        if "Config saved" not in body:
            raise AssertionError("the unchanged wifi page was not saved: %r" % body[-300:])
        if wifi_conf(t, "sta_password") != "known-station-pass":
            raise AssertionError("an empty station password field changed the saved password")
        if wifi_conf(t, "ap_password") != "known-ap-pass":
            raise AssertionError("an empty access point password field changed the saved password")


@test("a password typed into the wifi page replaces the saved one, even where open network was ticked", needs=("net",))
def wifi_page_typed_password_replaces(t):
    with StationsKept(t):
        form = read_form(t.portal(), WIFI)
        form["sta_open"] = "enable"
        form["sta_pswd"] = "typed-station-pass"
        form["ap_pswd"] = "typed-ap-pass"
        write_form(t.portal(), WIFI, form)
        if wifi_conf(t, "sta_password") != "typed-station-pass":
            raise AssertionError("the typed station password was not saved: %r" % wifi_conf(t, "sta_password"))
        if wifi_conf(t, "ap_password") != "typed-ap-pass":
            raise AssertionError("the typed access point password was not saved")
        if read_form(t.portal(), WIFI).get("sta_open"):
            raise AssertionError("a station saved with a password is shown as an open network")


@test("ticking open network on the wifi page clears that station's password", needs=("net",))
def wifi_page_open_network_clears(t):
    with StationsKept(t):
        known_passwords(t)
        form = read_form(t.portal(), WIFI)
        if form.get("sta_open"):
            raise AssertionError("a station with a saved password is shown as an open network")
        form["sta_open"] = "enable"
        write_form(t.portal(), WIFI, form)
        if wifi_conf(t, "sta_password") != "":
            raise AssertionError("open network was ticked but the password is still saved")
        if "enable" != read_form(t.portal(), WIFI).get("sta_open"):
            raise AssertionError("a station saved without a password is not shown as an open network")


@test("a station row renamed on the wifi page with an empty password does not take the old network's password", needs=("net",))
def wifi_page_renamed_row_drops_old_password(t):
    with StationsKept(t):
        known_passwords(t)
        form = read_form(t.portal(), WIFI)
        form["sta_ssid"] = "renamed-row"
        write_form(t.portal(), WIFI, form)
        if wifi_conf(t, "sta_ssid") != "renamed-row":
            raise AssertionError("the renamed row was not saved: %r" % wifi_conf(t, "sta_ssid"))
        if wifi_conf(t, "sta_password") != "":
            raise AssertionError("a renamed station took the password saved for the old name")
