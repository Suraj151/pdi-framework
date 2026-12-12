#!/usr/bin/env python3

"""
The web portal: who it lets in, and what it lets them do.

Driven over http rather than through the shell, but the shell is still here —
it is what says whether the portal really did what it reported. A file said to
be uploaded is read back on the target; a file said to be deleted is looked for
there. That pairing is the point: neither view alone can tell a working portal
from one that answers politely and does nothing.

Skipped whole when the target serves no http port, so a build without the web
server reports that rather than a page of failures.
"""

import socket
import time

from .registry import test, expect_in, expect_not_in, Skip

# every settings page the portal can carry; a build without a service simply
# does not register its route, and that answers 404
SETTINGS_PAGES = (
    ("/dashboard", "the dashboard"),
    ("/wifi-config", "the wifi settings"),
    ("/login-config", "the change password page"),
    ("/ota-config", "the firmware page"),
    ("/email-config", "the email settings"),
    ("/mqtt-manage", "the mqtt settings"),
    ("/gpio-manage", "the gpio settings"),
    ("/device-register-config", "the iot registration page"),
    ("/storage", "the storage browser"),
)

# a token of the right shape that was never issued
FORGED_TOKEN = "deadbeef" * 4


def a_page(portal, path, what):
    answer = portal.get(path)
    if 404 == answer.status:
        raise Skip("%s is not in this build" % what)

    if 200 != answer.status:
        raise AssertionError("%s answered %d" % (what, answer.status))

    expect_in("<html", answer.body, what)
    return answer


def upload(t, portal, name, blob, location="/storage"):
    """Put a file on the target through the portal and return the response."""
    return portal.post_multipart(
        "/storage-fileupload",
        {"csrf": portal.csrf(), "loc": location},
        [("nf", name, blob)],
    )


def listing(portal, path=""):
    """The storage browser's own view of a directory."""
    answer = portal.get("/storage-filelist%s" % ("?cp=%s" % path if path else ""))
    if 200 != answer.status:
        raise AssertionError("the file list answered %d" % answer.status)

    return answer.json()


@test("an unauthenticated request for a settings page is sent to the login form")
def unauthenticated_is_redirected(t):
    portal = t.portal(login=False)

    answer = portal.get("/dashboard")
    if answer.status not in (301, 302, 303, 307, 308):
        raise AssertionError("an unauthenticated dashboard answered %d, not a redirect"
                             % answer.status)

    expect_in("/login", answer.location, "where an unauthenticated client is sent")


@test("the wrong password is refused and issues no session")
def wrong_password_refused(t):
    portal = t.portal(login=False)

    portal.login(t.username, "not-the-password")
    if portal.session_cookie() is not None:
        raise AssertionError("the portal issued a session for a wrong password")

    # and the failure must not have locked out the account for the next test
    portal.forget()
    portal.login(t.username, t.password)
    if portal.session_cookie() is None:
        raise AssertionError("the right password was refused after a wrong one")


@test("logging in issues a session cookie a script cannot read")
def session_cookie_attributes(t):
    portal = t.portal(login=False)

    answer = portal.login(t.username, t.password)
    if not answer.cookies:
        raise AssertionError("logging in set no cookie (status %d)" % answer.status)

    issued = answer.cookies[0]
    for attribute in ("HttpOnly", "Path=/", "SameSite"):
        expect_in(attribute, issued, "the session cookie")


@test("a token that was never issued is not a session")
def forged_token_refused(t):
    portal = t.portal(login=False)

    # the name the portal itself uses, learned by logging in and out again
    portal.login(t.username, t.password)
    name = None
    for key, value in portal.jar.items():
        if "session" in key:
            name = key
    portal.logout()

    if name is None:
        raise Skip("the portal named no session cookie")

    portal.jar = {name: FORGED_TOKEN}
    answer = portal.get("/dashboard")

    if 200 == answer.status:
        raise AssertionError("a forged token was accepted as a session")


@test("logging out stops the cookie working")
def logout_ends_the_session(t):
    portal = t.portal()

    if 200 != portal.get("/dashboard").status:
        raise AssertionError("the dashboard was not reachable while logged in")

    held = dict(portal.jar)
    portal.logout()

    # the cookie the browser was holding, replayed after the logout
    portal.jar = held
    answer = portal.get("/dashboard")

    if 200 == answer.status:
        raise AssertionError("the session survived a logout")


@test("two logins are two different sessions")
def sessions_are_distinct(t):
    first = t.portal()
    token = first.session_cookie()
    first.logout()

    second = t.portal()
    if second.session_cookie() == token:
        raise AssertionError("a second login reissued the same token")


@test("an unknown path does not leave its session behind for the next client")
def session_does_not_outlive_the_request(t):
    """
    A request for something that is not a route is answered by the not found
    handler, which resolves the session like any other. If that session is
    still current when the next request arrives, a client with no cookie at all
    is served as whoever asked last — including files it should never see.
    """
    portal = t.portal()
    portal.get("/no-such-path-here")

    stranger = t.portal(login=False)
    answer = stranger.get("/dashboard")

    if 200 == answer.status:
        raise AssertionError("a client with no cookie was served the dashboard")


@test("every settings page in the build renders")
def settings_pages_render(t):
    portal = t.portal()

    rendered = 0
    for path, what in SETTINGS_PAGES:
        try:
            a_page(portal, path, what)
            rendered += 1
        except Skip:
            continue

    if 0 == rendered:
        raise Skip("this build carries no settings pages")


@test("the firmware page offers both ways to flash")
def firmware_page_offers_both_routes(t):
    """
    Two paths to new firmware: fetched from an ota host, or flashed from an
    image already on storage. The page is only read here — nothing on a real
    board is ever asked to flash by the suite.
    """
    portal = t.portal()

    page = a_page(portal, "/ota-config", "the firmware page")
    expect_in("action='/ota-config'", page.body, "the ota host form")
    expect_in("Flash From Storage", page.body, "the flash from storage section")
    expect_in("csrf", page.body, "the firmware form carries a csrf token")


PASSWORD_MAX = 64  # USER_STORE_PASSWORD_MAX


def password_maxlengths(body):
    """The maxlength of every password field in a page."""
    import re
    found = []
    for field in re.findall(r"<input[^>]*type=['\"]password['\"][^>]*>", body):
        size = re.search(r"maxlength=['\"]?(\d+)", field)
        found.append(int(size.group(1)) if size else None)
    return found


@test("the login page lets a password as long as the limit be typed")
def login_page_password_length(t):
    portal = t.portal(login=False)
    page = portal.get("/login")
    sizes = password_maxlengths(page.body)
    if not sizes or any(size != PASSWORD_MAX for size in sizes):
        raise AssertionError("the login page's password field takes %r characters, the limit is %d" % (sizes, PASSWORD_MAX))


@test("the change password page lets a password as long as the limit be typed")
def login_config_password_length(t):
    portal = t.portal()
    page = a_page(portal, "/login-config", "the change password page")
    sizes = password_maxlengths(page.body)
    if len(sizes) < 3 or any(size != PASSWORD_MAX for size in sizes):
        raise AssertionError("the change password fields take %r characters, the limit is %d" % (sizes, PASSWORD_MAX))


@test("an unknown page is reported as not found")
def unknown_page_is_not_found(t):
    portal = t.portal()

    answer = portal.get("/no-such-page-at-all")
    if 404 != answer.status:
        raise AssertionError("an unknown page answered %d" % answer.status)


@test("a state changing post without a csrf token is refused")
def post_without_csrf_refused(t):
    portal = t.portal()

    answer = portal.post("/login-config", {
        "cpswd": t.password,
        "npswd": "no-such-password",
        "rpswd": "no-such-password",
    })

    if 200 == answer.status:
        raise AssertionError("a post with no csrf token was accepted")

    # and the password it tried to set must not work
    other = t.portal(login=False)
    other.login(t.username, "no-such-password")
    if other.session_cookie() is not None:
        raise AssertionError("the refused post changed the password anyway")


@test("a state changing post with the wrong csrf token is refused")
def post_with_wrong_csrf_refused(t):
    portal = t.portal()

    answer = portal.post("/login-config", {
        "csrf": FORGED_TOKEN,
        "cpswd": t.password,
        "npswd": "no-such-password",
        "rpswd": "no-such-password",
    })

    if 200 == answer.status:
        raise AssertionError("a post with a forged csrf token was accepted")

    other = t.portal(login=False)
    other.login(t.username, "no-such-password")
    if other.session_cookie() is not None:
        raise AssertionError("the refused post changed the password anyway")


@test("a refused post is sent back to its page with see other, not a permanent redirect")
def refused_post_sees_other(t):
    portal = t.portal()
    a_page(portal, "/ota-config", "the firmware page")

    answer = portal.post("/ota-config", {"csrf": FORGED_TOKEN, "probe": "1"})
    if 303 != answer.status:
        raise AssertionError("a refused post answered %d, not 303 See Other" % answer.status)
    if not answer.location:
        raise AssertionError("the 303 for a refused post names no location")


@test("a form body past the portal's limit is refused as too large and saves nothing")
def oversized_form_refused(t):
    from .test_mqtt import read_form
    portal = t.portal()
    a_page(portal, "/ota-config", "the firmware page")
    before = read_form(portal, "/ota-config")
    field = next(iter(before))

    fields = {field: "x" * 5000, "csrf": portal.csrf()}
    answer = portal.post("/ota-config", fields)
    if 413 != answer.status:
        raise AssertionError("a %d byte form answered %d, not 413" % (5000 + len(field), answer.status))

    if read_form(portal, "/ota-config") != before:
        raise AssertionError("the oversized form changed the firmware settings")
    if 200 != portal.get("/ota-config").status:
        raise AssertionError("the portal did not serve the page after the refused request")


@test("a settings page given its fields in a GET query saves nothing")
def get_query_saves_nothing(t):
    from .test_mqtt import read_form
    from urllib.parse import urlencode

    portal = t.portal()
    tried = 0
    for path, change in (("/gpio-server", {"hst": "http://get.example", "prt": "81", "frq": "9"}),
                         ("/ota-config", {"hst": "http://get.example", "prt": "81"}),
                         ("/mqtt-general-config", {"hst": "get.example", "prt": "1884"}),
                         ("/email-config", {"ml_dmn": "get.example", "ml_srvr": "get.example"})):
        if 404 == portal.get(path).status:
            continue
        before = read_form(portal, path)
        fields = dict(before)
        fields.update(change)
        portal.get("%s?%s" % (path, urlencode(fields)))
        after = read_form(portal, path)
        if after != before:
            raise AssertionError("a GET to %s saved the page: %r became %r" % (path, before, after))
        tried += 1

    if 0 == tried:
        raise Skip("this build serves none of the settings pages")


@test("a file is not deleted by a GET to the delete route", needs=("echo", "cat", "rm"))
def get_does_not_delete(t):
    name = "portal_get_kept.txt"
    t.run("echo kept > /%s" % name)
    try:
        t.portal().get("/storage-filedel?df=/%s&loc=/storage" % name)
        expect_in("kept", t.run("cat /%s" % name), "the file after a GET to the delete route")
    finally:
        t.run("rm /%s" % name)


@test("the csrf token is not the session token")
def csrf_is_its_own_secret(t):
    portal = t.portal()

    token = portal.csrf()
    if token == portal.session_cookie():
        raise AssertionError("the csrf token is the session token, so a cookie "
                             "that leaks carries the csrf secret with it")


@test("the storage browser lists a file made on the target", needs=("echo", "rm"))
def listing_shows_a_shell_file(t):
    portal = t.portal()
    name = "portal_seen.txt"

    t.run("rm /%s" % name)
    t.run("echo portal > /%s" % name)

    try:
        names = [item["n"] for item in listing(portal)["lst"]]
        if name not in names:
            raise AssertionError("the file list did not show %s:\n%s" % (name, names))
    finally:
        t.run("rm /%s" % name)


@test("a file name carrying markup and quotes is listed as text", needs=("echo", "rm"))
def listing_carries_an_awkward_name(t):
    portal = t.portal()
    name = '<i>q"x\\.txt'
    quoted = "'/%s'" % name

    t.run("rm %s" % quoted)
    t.run("echo portal > %s" % quoted)

    try:
        if name not in t.run("ls -la /"):
            raise Skip("the shell could not make %r on this target" % name)

        names = [item["n"] for item in listing(portal)["lst"]]
        if name not in names:
            raise AssertionError("the file list did not carry %r whole:\n%s" % (name, names))
    finally:
        t.run("rm %s" % quoted)


@test("the storage page writes listed names as text, never as markup")
def storage_page_never_parses_a_name(t):
    page = t.portal().get("/storage")
    if 404 == page.status:
        raise Skip("this build serves no storage browser")

    # a name is the one value here a user other than the viewer chooses, so
    # a name parsed as markup runs that user's script with the viewer's session
    for at in [i for i in range(len(page.body)) if page.body.startswith("innerHTML=", i)]:
        assigned = page.body[at + len("innerHTML="):at + len("innerHTML=") + 40]
        if "it.n" in assigned or "it.l" in assigned or "location" in assigned or assigned.startswith("`"):
            raise AssertionError("the page parses listed text as markup: innerHTML=%s" % assigned)


@test("the storage browser reports permissions and ownership", needs=("echo", "rm"))
def listing_reports_permissions(t):
    portal = t.portal()
    name = "portal_perms.txt"

    t.run("rm /%s" % name)
    t.run("echo portal > /%s" % name)

    try:
        row = None
        for item in listing(portal)["lst"]:
            if item["n"] == name:
                row = item

        if row is None:
            raise AssertionError("the file list did not show %s" % name)

        if "p" not in row or len(row["p"]) < 9:
            raise AssertionError("no permission string in the listing row: %s" % row)

        if "o" not in row:
            raise Skip("this build reports no ownership in the file list")

        if not row["o"]:
            raise AssertionError("the listing reported an empty owner: %s" % row)
    finally:
        t.run("rm /%s" % name)


@test("a file uploaded through the portal is on the target", needs=("cat", "rm"))
def upload_reaches_the_target(t):
    portal = t.portal()
    name = "portal_up.txt"

    t.run("rm /%s" % name)
    try:
        answer = upload(t, portal, name, b"uploaded by the portal\n")
        if answer.status not in (200, 301, 302, 303):
            raise AssertionError("the upload answered %d" % answer.status)

        expect_in("uploaded by the portal", t.run("cat /%s" % name),
                  "what the target holds after an upload")
    finally:
        t.run("rm /%s" % name)


@test("an uploaded file comes back byte for byte", needs=("rm",))
def upload_is_byte_exact(t):
    """
    A nul in the middle, a bare carriage return and a line ending that is not
    the platform's: each one of these has been lost by a parser that treated
    the body as text. The file is fetched back over http because that is the
    only view that can show every byte.
    """
    portal = t.portal()
    name = "portal_bin.dat"
    blob = b"head\x00\r\nmid\xff\xfe\x00tail\r\n" + bytes(range(256))

    t.run("rm /%s" % name)
    try:
        upload(t, portal, name, blob)

        fetched = portal.get("/%s" % name)
        if 200 != fetched.status:
            raise Skip("this build does not serve stored files back over http")

        if fetched.raw != blob:
            raise AssertionError("the file changed in transit: sent %d bytes, "
                                 "got %d back\nsent: %r\ngot:  %r"
                                 % (len(blob), len(fetched.raw),
                                    blob[:48], fetched.raw[:48]))
    finally:
        t.run("rm /%s" % name)


@test("a file uploaded through the portal belongs to whoever uploaded it",
      needs=("rm",))
def upload_is_owned_by_the_uploader(t):
    portal = t.portal()
    name = "portal_owned.txt"

    t.run("rm /%s" % name)
    try:
        upload(t, portal, name, b"owned\n")

        row = None
        for item in listing(portal)["lst"]:
            if item["n"] == name:
                row = item

        if row is None:
            raise AssertionError("the uploaded file is not in the listing")

        if "o" not in row:
            raise Skip("this build reports no ownership in the file list")

        if row["o"] != t.username:
            raise AssertionError("the upload landed owned by %r, not %r"
                                 % (row["o"], t.username))
    finally:
        t.run("rm /%s" % name)


@test("a file deleted through the portal is gone from the target",
      needs=("echo", "cat", "rm"))
def delete_removes_the_file(t):
    portal = t.portal()
    name = "portal_del.txt"

    t.run("rm /%s" % name)
    t.run("echo doomed > /%s" % name)

    try:
        answer = portal.post("/storage-filedel", {
            "csrf": portal.csrf(),
            "df": "/%s" % name,
            "loc": "/storage",
        })

        if answer.status not in (200, 301, 302, 303):
            raise AssertionError("the delete answered %d" % answer.status)

        left = t.run("cat /%s" % name)
        expect_not_in("doomed", left, "the file after the portal deleted it")
    finally:
        t.run("rm /%s" % name)


@test("a delete the logged in user may not do is refused",
      needs=("useradd", "userdel", "echo", "chmod", "cat", "rm"))
def delete_honours_permissions(t):
    """
    The portal runs a file operation as the user whose cookie it carries, so a
    file that user cannot touch from the shell must not be removable from the
    browser either.
    """
    name = "portal_guarded.txt"
    account = "portalusr"

    t.run("userdel u=%s" % account)
    out = t.run("useradd u=%s p=%s" % (account, "portalpw1"))
    if "root required" in out:
        raise Skip("not root on this target")
    if "added" not in out and "exists" not in out:
        raise Skip("this target would not make a scratch account: %s" % out)

    t.run("rm /%s" % name)
    t.run("echo guarded > /%s" % name)
    t.run("chmod 600 /%s" % name)

    try:
        portal = t.portal(username=account, password="portalpw1")

        answer = portal.post("/storage-filedel", {
            "csrf": portal.csrf(),
            "df": "/%s" % name,
            "loc": "/storage",
        })

        if answer.status not in (200, 301, 302, 303):
            raise AssertionError("the delete answered %d" % answer.status)

        expect_in("guarded", t.run("cat /%s" % name),
                  "a file the portal user may not delete")
    finally:
        t.run("rm /%s" % name)
        t.run("userdel u=%s" % account)


def scratch_account(t, account):
    """A fresh account with its own home, or a skip when the target cannot make one."""
    t.run("userdel u=%s" % account)
    out = t.run("useradd u=%s p=%s" % (account, "portalpw1"))
    if "root required" in out:
        raise Skip("not root on this target")
    if "added" not in out:
        raise Skip("this target would not make a scratch account: %s" % out)


@test("a user uploads into their own home from the portal",
      needs=("useradd", "userdel", "cat", "ls"))
def upload_into_users_home(t):
    """
    The server stages an upload before it knows the session, then hands it to
    the signed in user. Taking it out of the staging directory is the server's
    step; the user only has to be allowed to write where it lands.
    """
    account = "portalup"
    name = "portal_home.txt"
    scratch_account(t, account)
    try:
        portal = t.portal(username=account, password="portalpw1")
        answer = upload(t, portal, name, b"a user's own upload\n",
                        location="/storage?cp=/home/%s" % account)
        if answer.status not in (200, 301, 302, 303):
            raise AssertionError("the upload answered %d" % answer.status)

        expect_in("a user's own upload", t.run("cat /home/%s/%s" % (account, name)),
                  "what the user's home holds after the upload")
        expect_in(account, t.run("ls -la /home/%s" % account),
                  "the owner of the uploaded file")
    finally:
        t.run("userdel u=%s" % account)


@test("an upload into a directory the user may not write is refused",
      needs=("useradd", "userdel", "cat", "rm"))
def upload_honours_permissions(t):
    account = "portalro"
    name = "portal_denied.txt"
    scratch_account(t, account)
    t.run("rm /%s" % name)
    try:
        portal = t.portal(username=account, password="portalpw1")
        upload(t, portal, name, b"should not land\n", location="/storage")

        expect_not_in("should not land", t.run("cat /%s" % name),
                      "the root directory after a user's upload into it")
    finally:
        t.run("rm /%s" % name)
        t.run("userdel u=%s" % account)


@test("an uploaded file's own name cannot place it outside the staging directory",
      needs=("cat", "rm"))
def upload_name_cannot_climb_out(t):
    portal = t.portal()
    name = "portal_escape.txt"
    t.run("rm /etc/%s" % name)
    t.run("rm /%s" % name)
    try:
        upload(t, portal, "../etc/" + name, b"escaped staging\n")

        expect_not_in("escaped staging", t.run("cat /etc/%s" % name),
                      "/etc after an upload whose file name climbs out of staging")
        expect_in("escaped staging", t.run("cat /%s" % name),
                  "the target after an upload whose name carried a directory")
    finally:
        t.run("rm /etc/%s" % name)
        t.run("rm /%s" % name)


@test("a refused upload leaves nothing staged", needs=("useradd", "userdel", "ls", "rm"))
def refused_upload_leaves_nothing_staged(t):
    account = "portalst"
    name = "portal_staged_left.txt"
    scratch_account(t, account)
    try:
        portal = t.portal(username=account, password="portalpw1")
        upload(t, portal, name, b"refused\n", location="/storage")

        expect_not_in(name, t.run("ls -la /temp"), "the staging directory after a refused upload")
    finally:
        t.run("rm /%s" % name)
        t.run("rm /temp/%s" % name)
        t.run("userdel u=%s" % account)


@test("an upload refused for its csrf token leaves nothing staged", needs=("ls", "rm"))
def csrf_refused_upload_leaves_nothing_staged(t):
    name = "portal_nocsrf.txt"
    t.run("rm /temp/%s" % name)
    try:
        portal = t.portal()
        portal.post_multipart("/storage-fileupload", {"loc": "/storage"},
                              [("nf", name, b"no csrf\n")])
        expect_not_in(name, t.run("ls -la /temp"), "the staging directory after an upload with no csrf")
        expect_not_in(name, t.run("ls -la /"), "the root after an upload with no csrf")
    finally:
        t.run("rm /temp/%s" % name)
        t.run("rm /%s" % name)


@test("an upload under a field the page does not take leaves nothing staged", needs=("ls", "rm"))
def unknown_field_upload_leaves_nothing_staged(t):
    name = "portal_field.txt"
    t.run("rm /temp/%s" % name)
    try:
        portal = t.portal()
        portal.post_multipart("/storage-fileupload", {"csrf": portal.csrf(), "loc": "/storage"},
                              [("notthefield", name, b"wrong field\n")])
        expect_not_in(name, t.run("ls -la /temp"), "the staging directory after an upload under another field")
    finally:
        t.run("rm /temp/%s" % name)
        t.run("rm /%s" % name)


@test("an upload cannot climb out of the user's home with a dot dot",
      needs=("useradd", "userdel", "cat", "rm"))
def upload_cannot_climb_out(t):
    account = "portaldd"
    name = "portal_climb.txt"
    scratch_account(t, account)
    t.run("rm /etc/%s" % name)
    try:
        portal = t.portal(username=account, password="portalpw1")
        upload(t, portal, name, b"climbed out\n",
               location="/storage?cp=/home/%s/../../etc" % account)

        expect_not_in("climbed out", t.run("cat /etc/%s" % name),
                      "/etc after an upload aimed at it through a dot dot")
    finally:
        t.run("rm /etc/%s" % name)
        t.run("userdel u=%s" % account)


@test("a user makes a folder in their home from the portal but not in the root",
      needs=("useradd", "userdel", "ls", "rm"))
def folder_honours_permissions(t):
    account = "portalmk"
    scratch_account(t, account)
    t.run("rm /portal_rootdir")
    try:
        portal = t.portal(username=account, password="portalpw1")
        portal.post("/storage-fileupload", {
            "csrf": portal.csrf(),
            "loc": "/storage?cp=/home/%s" % account,
            "nd": "portal_mine",
        })
        portal.post("/storage-fileupload", {
            "csrf": portal.csrf(),
            "loc": "/storage",
            "nd": "portal_rootdir",
        })

        expect_in("portal_mine", t.run("ls -la /home/%s" % account),
                  "the user's home after making a folder there")
        expect_not_in("portal_rootdir", t.run("ls -la /"),
                      "the root directory after a user tried to make a folder there")
    finally:
        t.run("rm /portal_rootdir")
        t.run("userdel u=%s" % account)


@test("the portal moves only a staged upload, never a file named by the user",
      needs=("useradd", "userdel", "cat", "ls"))
def upload_moves_only_staged_files(t):
    """
    The name of the staged file comes back in the form, so a user could name
    any file on the target instead. Whatever is named that the server did not
    stage stays where it is.
    """
    account = "portalnf"
    scratch_account(t, account)
    try:
        portal = t.portal(username=account, password="portalpw1")
        portal.post("/storage-fileupload", {
            "csrf": portal.csrf(),
            "loc": "/storage?cp=/home/%s" % account,
            "nf": "/etc/passwd",
        })

        expect_in(":0:0:", t.run("cat /etc/passwd"), "/etc/passwd after the forged move")
        expect_not_in("passwd", t.run("ls -la /home/%s" % account),
                      "the user's home after the forged move")
    finally:
        t.run("userdel u=%s" % account)


def drain(sock, quiet=1.0):
    """Read until the peer has said nothing for a while, and return what came."""
    got = b""
    sock.settimeout(quiet)
    while True:
        try:
            chunk = sock.recv(1024)
        except socket.timeout:
            return got
        if not chunk:
            return got
        got += chunk


@test("a plain http request is answered while a secure client idles on the server")
def plain_http_not_starved(t):
    """
    The server serves one client at a time and hands an idle keep-alive client
    over when someone else is waiting. A browser that has just loaded a secure
    page keeps that connection open, and a request to port 80 behind it was only
    answered once the keep-alive ran out, thirty seconds later. The secure
    connection is held idle here, as the browser holds it, and the plain request
    has to be answered well inside that window.
    """
    from ..driver.portal import _tls_context, DEFAULT_PORT

    portal = t.portal(login=False)
    if not portal.secure:
        raise Skip("this target serves plain http, so there is no second port to wait on")

    budget = 10.0
    held = _tls_context().wrap_socket(
        socket.create_connection((portal.host, portal.port), timeout=portal.timeout))
    plain = None
    try:
        held.sendall(b"GET /login HTTP/1.1\r\nHost: %s\r\nConnection: keep-alive\r\n\r\n"
                     % portal.host.encode())
        if b"HTTP/1." not in drain(held):
            raise AssertionError("the secure connection was never answered")

        began = time.time()
        plain = socket.create_connection((portal.host, DEFAULT_PORT), timeout=budget)
        plain.sendall(b"GET / HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n\r\n"
                      % portal.host.encode())
        try:
            first = plain.recv(64)
        except socket.timeout:
            raise AssertionError("port %d answered nothing in %.0f s while a secure client idled"
                                 % (DEFAULT_PORT, budget))

        waited = time.time() - began
        if not first.startswith(b"HTTP/1."):
            raise AssertionError("port %d answered %r" % (DEFAULT_PORT, first))
        if waited >= budget:
            raise AssertionError("port %d took %.1f s while a secure client idled"
                                 % (DEFAULT_PORT, waited))
    finally:
        held.close()
        if plain is not None:
            plain.close()


@test("a portal user is refused a file they may not read and served one they may",
      needs=("echo", "chmod", "rm", "useradd", "userdel"))
def portal_download_checks_read_permission(t):
    from .test_users import scratch_user, drop_user
    name, password = "f7reader", "F7ReaderPass42"
    secret, shared = "/f7_secret.txt", "/f7_shared.txt"
    scratch_user(t, name, password)
    t.run("echo root only > %s" % secret)
    t.run("chmod 0600 %s" % secret)
    t.run("echo for everyone > %s" % shared)
    t.run("chmod 0644 %s" % shared)
    try:
        portal = t.portal(login=False)
        answer = portal.login(name, password)
        if portal.session_cookie() is None:
            import re
            said = re.findall(r"(Wrong Credentials\.|Too many attempts[^<]*|No session slot free\.)", answer.body)
            raise AssertionError("the portal refused %s: %s" % (name, said or answer.status))
        portal.timeout = 8.0
        try:
            refused = portal.get(secret, attempts=1)
        except Exception as err:
            raise AssertionError("a file the user may not read gave no answer (%s)" % type(err).__name__)
        if 401 != refused.status:
            raise AssertionError("a file the user may not read answered %d, not 401" % refused.status)
        if "root only" in refused.body:
            raise AssertionError("the refused file's content was sent")

        served = portal.get(shared, attempts=1)
        if 200 != served.status or "for everyone" not in served.body:
            raise AssertionError("a file the user may read answered %d: %r" % (served.status, served.body[:60]))
    finally:
        t.run("rm %s" % secret)
        t.run("rm %s" % shared)
        drop_user(t, name)


def portal_socket(portal, port=None, timeout=10.0):
    """A connection to the portal's own port, wrapped the way the portal speaks."""
    from ..driver.portal import _tls_context
    sock = socket.create_connection((portal.host, port or portal.port), timeout=timeout)
    sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
    if portal.secure and port is None:
        sock = _tls_context().wrap_socket(sock)
    return sock


def ask(portal, request, budget=10.0, port=None):
    """
    Send one raw request and read until the target closes or the budget runs out.
    Returns what came and whether the target closed inside the budget.
    """
    sock = portal_socket(portal, port, timeout=budget)
    began = time.time()
    got, closed = b"", False
    try:
        sock.sendall(request)
        while time.time() - began < budget:
            sock.settimeout(max(0.1, budget - (time.time() - began)))
            try:
                chunk = sock.recv(4096)
            except socket.timeout:
                break
            if not chunk:
                closed = True
                break
            got += chunk
    finally:
        sock.close()
    return got, closed


def split_reply(raw, what):
    """The status line, the headers by lower-case name, and the body bytes."""
    head, sep, body = raw.partition(b"\r\n\r\n")
    if not sep:
        raise AssertionError("%s: no complete header block in %r" % (what, raw[:120]))
    lines = head.decode(errors="replace").split("\r\n")
    headers = {}
    for line in lines[1:]:
        key, _, value = line.partition(":")
        headers[key.strip().lower()] = value.strip()
    return lines[0], headers, body


def dechunk(body, what):
    """The payload of a chunked body, and whatever followed its last chunk."""
    out, at = b"", 0
    while True:
        end = body.find(b"\r\n", at)
        if end < 0:
            raise AssertionError("%s: a chunk size line is cut short" % what)
        size = int(body[at:end].split(b";")[0], 16)
        at = end + 2
        if 0 == size:
            if body[at:at + 2] != b"\r\n":
                raise AssertionError("%s: the last chunk is not closed by an empty line" % what)
            return out, body[at + 2:]
        out += body[at:at + size]
        if body[at + size:at + size + 2] != b"\r\n":
            raise AssertionError("%s: a %d byte chunk is not followed by a line break" % (what, size))
        at += size + 2


def read_chunked_reply(sock, what, budget=10.0):
    """Read one whole chunked reply off a connection that stays open."""
    got, began = b"", time.time()
    while time.time() - began < budget:
        sock.settimeout(max(0.1, budget - (time.time() - began)))
        try:
            chunk = sock.recv(4096)
        except socket.timeout:
            break
        if not chunk:
            break
        got += chunk
        if b"\r\n\r\n" in got:
            status, headers, body = split_reply(got, what)
            if b"\r\n0\r\n\r\n" in b"\r\n" + body:
                return status, headers, dechunk(body, what)[0]
    raise AssertionError("%s: no whole reply in %.0f s (%d bytes came)" % (what, budget, len(got)))


def login_page_bytes(portal):
    answer = portal.get("/login")
    if 200 != answer.status:
        raise AssertionError("the login page answered %d" % answer.status)
    return answer.raw


def expect_whole_unframed(t, portal, request, what, expect_status="200"):
    """An answer sent without chunks to a client that cannot read them, closed after."""
    raw, closed = ask(portal, request)
    status, headers, body = split_reply(raw, what)
    if expect_status not in status.split(" ")[1:2]:
        raise AssertionError("%s answered %r" % (what, status))
    if "transfer-encoding" in headers:
        raise AssertionError("%s was sent %r, which an HTTP/1.0 client cannot read"
                             % (what, headers["transfer-encoding"]))
    if "close" != headers.get("connection", ""):
        raise AssertionError("%s says Connection: %r, but its end is only marked by the close"
                             % (what, headers.get("connection")))
    if not closed:
        raise AssertionError("%s: the connection stayed open after the reply" % what)
    if not body.lstrip().startswith(b"<"):
        raise AssertionError("%s: the body does not start as a page, chunk framing left in it? %r"
                             % (what, body[:24]))
    return headers, body


@test("an http/1.0 request is sent the page whole, without chunks, and closed after it")
def http10_page_is_unchunked(t):
    portal = t.portal(login=False)
    page = login_page_bytes(portal)
    _, body = expect_whole_unframed(
        t, portal, b"GET /login HTTP/1.0\r\nHost: %s\r\n\r\n" % portal.host.encode(), "GET /login over HTTP/1.0")
    if body != page:
        raise AssertionError("HTTP/1.0 got %d bytes of the login page, HTTP/1.1 got %d" % (len(body), len(page)))


@test("an http/1.0 request that asks to keep the connection is still sent the page whole and closed")
def http10_keepalive_page_is_unchunked(t):
    portal = t.portal(login=False)
    page = login_page_bytes(portal)
    _, body = expect_whole_unframed(
        t, portal, b"GET /login HTTP/1.0\r\nHost: %s\r\nConnection: keep-alive\r\n\r\n" % portal.host.encode(),
        "GET /login over HTTP/1.0 with keep-alive")
    if body != page:
        raise AssertionError("HTTP/1.0 got %d bytes of the login page, HTTP/1.1 got %d" % (len(body), len(page)))


@test("an http/1.0 request for an unknown page is told it is not found, whole and unchunked")
def http10_not_found_is_unchunked(t):
    portal = t.portal(login=False)
    _, body = expect_whole_unframed(
        t, portal, b"GET /f185-no-such-page HTTP/1.0\r\nHost: %s\r\n\r\n" % portal.host.encode(),
        "an unknown page over HTTP/1.0", expect_status="404")
    if b"</html>" not in body.lower():
        raise AssertionError("the not found page over HTTP/1.0 is cut short: %r" % body[-60:])


@test("an http/1.1 request is still sent the page in chunks that add up to the page")
def http11_page_is_chunked(t):
    portal = t.portal(login=False)
    page = login_page_bytes(portal)
    raw, closed = ask(portal, b"GET /login HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n\r\n" % portal.host.encode())
    status, headers, body = split_reply(raw, "GET /login over HTTP/1.1")
    if "200" not in status:
        raise AssertionError("GET /login over HTTP/1.1 answered %r" % status)
    if "chunked" != headers.get("transfer-encoding", ""):
        raise AssertionError("HTTP/1.1 was sent the page without chunks: %r" % headers)
    payload, rest = dechunk(body, "GET /login over HTTP/1.1")
    if payload != page or rest:
        raise AssertionError("the chunks add up to %d bytes (+%d after the last), the page is %d"
                             % (len(payload), len(rest), len(page)))
    if not closed:
        raise AssertionError("an HTTP/1.1 request that asked to close was left open")


@test("an http/1.1 connection kept alive answers a second request and states its idle time in seconds")
def http11_keepalive_serves_twice(t):
    portal = t.portal(login=False)
    page = login_page_bytes(portal)
    request = b"GET /login HTTP/1.1\r\nHost: %s\r\nConnection: keep-alive\r\n\r\n" % portal.host.encode()
    sock = portal_socket(portal)
    try:
        for turn in ("first", "second"):
            sock.sendall(request)
            status, headers, payload = read_chunked_reply(sock, "the %s request kept alive" % turn)
            if "200" not in status or payload != page:
                raise AssertionError("the %s request kept alive answered %r with %d bytes"
                                     % (turn, status, len(payload)))
            if "keep-alive" != headers.get("connection", ""):
                raise AssertionError("the %s request kept alive says Connection: %r"
                                     % (turn, headers.get("connection")))
            stated = headers.get("keep-alive", "")
            if not stated.startswith("timeout="):
                raise AssertionError("the %s reply has no idle time: Keep-Alive %r" % (turn, stated))
            seconds = int(stated.split("=", 1)[1].split(",")[0])
            if not 0 < seconds <= 3600:
                raise AssertionError("the idle time is given as %d, which is not a number of seconds the "
                                     "connection is really kept" % seconds)
    finally:
        sock.close()


@test("an http/1.0 reply that carries its length keeps a connection asked to stay open")
def http10_keepalive_with_length_stays_open(t):
    portal = t.portal(login=False)
    host = portal.host.encode()
    sock = portal_socket(portal)
    try:
        sock.sendall(b"PUT /login HTTP/1.0\r\nHost: %s\r\nConnection: keep-alive\r\nContent-Length: 0\r\n\r\n" % host)
        got, began = b"", time.time()
        while b"\r\n\r\n" not in got and time.time() - began < 10.0:
            sock.settimeout(10.0)
            chunk = sock.recv(4096)
            if not chunk:
                raise AssertionError("the connection closed after a reply that carried its length")
            got += chunk
        status, headers, body = split_reply(got, "PUT /login over HTTP/1.0")
        if "405" not in status:
            raise AssertionError("PUT /login answered %r" % status)
        if "transfer-encoding" in headers or "content-length" not in headers:
            raise AssertionError("a reply with no body is framed as %r" % headers)
        if "keep-alive" != headers.get("connection", ""):
            raise AssertionError("a reply with its length says Connection: %r" % headers.get("connection"))
        sock.sendall(b"GET /login HTTP/1.0\r\nHost: %s\r\n\r\n" % host)
        rest = drain(sock, quiet=5.0)
        if not rest.startswith(b"HTTP/1.0 200"):
            raise AssertionError("the second request on the kept connection answered %r" % rest[:40])
    finally:
        sock.close()


def plain_port_of(portal):
    """The plain http port of a target that redirects it to its secure portal."""
    from ..driver.portal import DEFAULT_PORT, SHADOW_PORT_BASE
    if not portal.secure:
        raise Skip("this target serves plain http, so nothing is redirected")
    return DEFAULT_PORT + (SHADOW_PORT_BASE if portal.port >= SHADOW_PORT_BASE else 0)


@test("a plain http request redirected to https is closed after the redirect when it asked to close")
def redirect_closes_when_asked(t):
    portal = t.portal(login=False)
    port = plain_port_of(portal)
    host = portal.host.encode()
    for ask_close in (b"Connection: close\r\n", b""):
        what = "a redirect%s" % (" asked to close" if ask_close else " with no Connection header")
        raw, closed = ask(portal, b"GET /login HTTP/1.1\r\nHost: %s\r\n%s\r\n" % (host, ask_close),
                          budget=5.0, port=port)
        status, headers, _ = split_reply(raw, what)
        if "301" not in status or not headers.get("location", "").startswith("https://"):
            raise AssertionError("%s answered %r to %r" % (what, status, headers.get("location")))
        if "close" != headers.get("connection", ""):
            raise AssertionError("%s says Connection: %r" % (what, headers.get("connection")))
        if not closed:
            raise AssertionError("%s said close but the connection was still open after 5 s" % what)


@test("a plain http connection kept alive is redirected again on its second request")
def redirect_keepalive_serves_twice(t):
    portal = t.portal(login=False)
    port = plain_port_of(portal)
    sock = portal_socket(portal, port=port)
    try:
        for turn in ("first", "second"):
            sock.sendall(b"GET /login HTTP/1.1\r\nHost: %s\r\nConnection: keep-alive\r\n\r\n" % portal.host.encode())
            got, began = b"", time.time()
            while b"\r\n\r\n" not in got and time.time() - began < 10.0:
                sock.settimeout(10.0)
                chunk = sock.recv(4096)
                if not chunk:
                    raise AssertionError("the %s redirect closed a connection asked to stay open" % turn)
                got += chunk
            status, headers, _ = split_reply(got, "the %s redirect" % turn)
            if "301" not in status or "keep-alive" != headers.get("connection", ""):
                raise AssertionError("the %s redirect kept alive answered %r, Connection: %r"
                                     % (turn, status, headers.get("connection")))
    finally:
        sock.close()


def first_byte_ms(portal, port, settle):
    """Connect, wait settle seconds, ask, and time the reply's first byte."""
    sock = socket.create_connection((portal.host, port), timeout=10.0)
    try:
        sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        time.sleep(settle)
        began = time.time()
        sock.sendall(b"GET /f187 HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n\r\n" % portal.host.encode())
        if not sock.recv(1):
            raise AssertionError("the target closed without answering")
        return (time.time() - began) * 1000.0
    finally:
        sock.close()


SETTLE_S = 0.5
FIRST_BYTE_SAMPLES = 12
FIRST_BYTE_EXTRA_MAX_MS = 50.0


class RadioAwake(object):
    """
    Keeps this machine's own radio from dozing while replies are timed: a wireless
    client in power save holds a reply that misses its awake window until the next
    beacon, ~200 ms, which would be timed as the target's. A datagram to the
    target's discard port every 25 ms is enough; the target drops it.
    """

    def __init__(self, host):
        import threading
        self._host = host
        self._stop = threading.Event()
        self._thread = threading.Thread(target=self._run, daemon=True)

    def _run(self):
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        try:
            while not self._stop.wait(0.025):
                try:
                    sock.sendto(b"", (self._host, 9))
                except OSError:
                    pass
        finally:
            sock.close()

    def __enter__(self):
        self._thread.start()
        return self

    def __exit__(self, *exc):
        self._stop.set()
        self._thread.join()


@test("a request sent the moment its connection opens is answered as fast as one sent after it settles")
def request_at_connect_not_held(t):
    import statistics
    portal = t.portal(login=False)
    port = plain_port_of(portal) if portal.secure else portal.port
    at_once, settled = [], []
    with RadioAwake(portal.host):
        for _ in range(FIRST_BYTE_SAMPLES):
            at_once.append(first_byte_ms(portal, port, 0.0))
            time.sleep(0.2)
            settled.append(first_byte_ms(portal, port, SETTLE_S))
            time.sleep(0.2)
    extra = statistics.median(at_once) - statistics.median(settled)
    if extra > FIRST_BYTE_EXTRA_MAX_MS:
        raise AssertionError("a request sent at connect waits %.0f ms longer for its first byte (median %.0f ms "
                             "vs %.0f ms settled): %s" % (extra, statistics.median(at_once),
                             statistics.median(settled), " ".join("%.0f" % v for v in sorted(at_once))))


def tls_handshake(portal, settle):
    """
    One handshake over memory buffers, so every read is timed: the total in ms, and
    the gap between the first and last read of the server's closing flight.
    """
    import ssl
    from ..driver.portal import _tls_context
    context = _tls_context()
    context.maximum_version = ssl.TLSVersion.TLSv1_2
    sock = socket.create_connection((portal.host, portal.port), timeout=10.0)
    try:
        sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        time.sleep(settle)
        incoming, outgoing = ssl.MemoryBIO(), ssl.MemoryBIO()
        tls = context.wrap_bio(incoming, outgoing)
        began, flights, last_flight = time.time(), 0, []
        while True:
            try:
                tls.do_handshake()
                break
            except ssl.SSLWantReadError:
                pending = outgoing.read()
                if pending:
                    flights += 1
                    last_flight = []
                    sock.sendall(pending)
                data = sock.recv(16384)
                if not data:
                    raise AssertionError("the target closed during the handshake")
                if flights >= 2:
                    last_flight.append(time.time())
                incoming.write(data)
        total = (time.time() - began) * 1000.0
        gap = (last_flight[-1] - last_flight[0]) * 1000.0 if last_flight else 0.0
        return total, gap
    finally:
        sock.close()


HANDSHAKE_SAMPLES = 8
LAST_FLIGHT_GAP_MAX_MS = 20.0


@test("a tls handshake's closing flight from the target arrives in one piece")
def handshake_last_flight_whole(t):
    import statistics
    portal = t.portal(login=False)
    if not portal.secure:
        raise Skip("this target serves plain http")
    with RadioAwake(portal.host):
        gaps = [tls_handshake(portal, SETTLE_S)[1] for _ in range(HANDSHAKE_SAMPLES)]
    if statistics.median(gaps) > LAST_FLIGHT_GAP_MAX_MS:
        raise AssertionError("the closing flight's records arrive %.0f ms apart (median), each waiting on an "
                             "acknowledgement: %s" % (statistics.median(gaps), " ".join("%.0f" % g for g in sorted(gaps))))


@test("a client that sends its request and ends its sending gets the whole reply, then a clean close")
def half_closed_request_gets_its_reply(t):
    portal = t.portal(login=False)
    if portal.secure:
        raise Skip("the portal answers over tls; a half close is a plain tcp case")
    sock = socket.create_connection((portal.host, portal.port), timeout=8)
    try:
        sock.sendall(("GET /login HTTP/1.0\r\nHost: %s:%d\r\n\r\n" % (portal.host, portal.port)).encode())
        sock.shutdown(socket.SHUT_WR)
        sock.settimeout(0.3)
        out, ending = b"", "still open"
        end = time.time() + 15.0
        while time.time() < end:
            try:
                chunk = sock.recv(4096)
            except socket.timeout:
                continue
            except ConnectionResetError:
                ending = "reset"
                break
            if not chunk:
                ending = "closed"
                break
            out += chunk
        if not out.startswith(b"HTTP/1."):
            raise AssertionError("no reply to a request whose sender ended its sending (%s): %r" % (ending, out[:120]))
        head, _, body = out.partition(b"\r\n\r\n")
        for line in head.split(b"\r\n"):
            if line.lower().startswith(b"content-length:") and len(body) != int(line.split(b":", 1)[1]):
                raise AssertionError("the reply was cut: %d of %s body bytes (%s)" % (len(body), line, ending))
        if "closed" != ending:
            raise AssertionError("the connection did not end cleanly after the reply: %s" % ending)
    finally:
        sock.close()
