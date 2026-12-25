#include "mission/first_mission.hpp"

#include "sim/mission.hpp"
#include "sim/texts.hpp"

#include <chrono>
#include <cstdint>

namespace no_route_home::mission {

namespace {

using namespace std::chrono_literals;

// All numbers of the mission that can change after people play it.

// The units of work. The laptop does 100 of them in each second.
constexpr sim::Work work{.scan = 800, .connect = 200};
// A copy needs one unit for each kilobyte, so this file needs 40 seconds.
constexpr sim::Kilobytes size_of_prices{4000};
constexpr sim::TraceNumbers trace_of_web{.start_delay = 120s, .length = 180s};
constexpr sim::TraceNumbers trace_of_files{.start_delay = 45s, .length = 60s};

// Port 80 is open to everybody, port 21 has a weakness, and port 2210 needs a login. The note
// for new staff has the last one too.
constexpr std::uint16_t open_port = 80;
constexpr std::uint16_t weak_port = 21;
constexpr std::uint16_t login_port = 2210;

constexpr const char* laptop_address = "198.51.100.7";
constexpr const char* web_address = "203.0.113.40";
constexpr const char* files_address = "203.0.113.41";

// Places on the city with no panel of the screen in front of them.
constexpr sim::Crossing place_of_laptop{.column = 18, .row = 13};
constexpr sim::Crossing place_of_web{.column = 20, .row = 8};
constexpr sim::Crossing place_of_files{.column = 23, .row = 10};

constexpr const char* notes = "Things to do\n"
                              "- pay the rent before Friday\n"
                              "- buy a new battery for the laptop\n"
                              "- give the red umbrella back to Ines\n"
                              "\n"
                              "The workshop\n"
                              "- front door: the bell does not work, so knock\n"
                              "- back door: the key is under the third brick\n"
                              "- the light is on the left side\n"
                              "- close the door, because the cat runs away\n"
                              "\n"
                              "Never write a password in a file. Also not in this one.\n";

sim::Computer laptop() {
    const sim::Folder music{
        .name = "music",
        .folders = {},
        .files =
            {
                {.name = "night-bus.mp3", .content = sim::Kilobytes{4210}},
                {.name = "rain-on-tin.mp3", .content = sim::Kilobytes{3875}},
                {.name = "old-demo.mp3", .content = sim::Kilobytes{1960}},
                {
                    .name = "songs.txt",
                    .content = "Night Bus - 4:29\nRain on Tin - 4:07\nOld Demo - 2:05\n",
                },
            },
    };
    const sim::Folder home{
        .name = "wren",
        .folders = {{.name = "loot", .folders = {}, .files = {}}, music},
        .files = {{.name = "notes.txt", .content = notes}},
    };
    const sim::Folder system{
        .name = "system",
        .folders = {},
        .files = {{.name = "version.txt", .content = "Crow OS 2.6\n"}},
    };
    return {
        .name = "laptop",
        .address = laptop_address,
        .root =
            {
                .name = "",
                .folders = {{.name = "home", .folders = {home}, .files = {}}, system},
                .files = {},
            },
        .users =
            {
                {
                    .name = "wren",
                    .home = "/home/wren",
                    .can_read = {"/"},
                    .can_write = {"/home/wren"},
                },
            },
        .services = {},
        .crossing = place_of_laptop,
    };
}

constexpr const char* web_readme = "Marrowby Paper - paper and card since 1931\n"
                                   "\n"
                                   "This computer has the pages of our web site.\n"
                                   "The folder old has files that nobody uses any more.\n";

constexpr const char* catalog = "Writing paper, 80 g      A4, A5\n"
                                "Kraft paper, 120 g       rolls of 50 m\n"
                                "Card, 250 g              white, cream, moss\n"
                                "Prices: please call our office\n";

constexpr const char* contact = "Marrowby Paper, 12 Mill Lane\n"
                                "The office is open from 8 to 17, not on Sunday.\n";

// The quiet way: the player finds the login for port 2210 here.
constexpr const char* new_staff = "Welcome to Marrowby Paper!\n"
                                  "\n"
                                  "- Your coat goes on hook 9.\n"
                                  "- Lunch is at 12:30. The soup is good on Tuesday.\n"
                                  "- For the file server, use port 2210 until you have your\n"
                                  "  own login: user trainee, password watermark\n";

constexpr const char* menu = "Monday    potato pie\n"
                             "Tuesday   onion soup\n"
                             "Friday    fish\n";

// The web server. Its guest can delete nothing, so the note always stays.
sim::Computer web_server() {
    const sim::Folder old{
        .name = "old",
        .folders = {},
        .files =
            {
                {.name = "lunch-2003.txt", .content = menu},
                {.name = "new-staff.txt", .content = new_staff},
                {.name = "mill-photo.jpg", .content = sim::Kilobytes{340}},
            },
    };
    const sim::Folder site{
        .name = "site",
        .folders = {old},
        .files =
            {
                {.name = "readme.txt", .content = web_readme},
                {.name = "catalog.txt", .content = catalog},
                {.name = "contact.txt", .content = contact},
            },
    };
    const sim::Folder log{
        .name = "log",
        .folders = {},
        .files =
            {
                {
                    .name = "0303-101554.log",
                    .content = "2005-03-03 10:15:54 login of guest from 203.0.113.77",
                },
                {
                    .name = "0303-162231.log",
                    .content = "2005-03-03 16:22:31 login of guest from 192.0.2.118",
                },
            },
    };
    return {
        .name = "marrowby-web",
        .address = web_address,
        .root = {.name = "", .folders = {log, site}, .files = {}},
        .users =
            {
                {
                    .name = "guest",
                    .home = "/site",
                    .can_read = {"/site", "/log"},
                    .can_write = {},
                },
            },
        .services =
            {
                {
                    .port = open_port,
                    .name = "leaflet",
                    .version = "1.3",
                    .access = sim::Access::open,
                },
            },
        .log_folder = "/log",
        .trace = trace_of_web,
        .crossing = place_of_web,
    };
}

constexpr const char* files_readme = "Marrowby Paper - file server, only for staff\n"
                                     "\n"
                                     "Each user can read this folder. Prices are in sales.\n"
                                     "Each login writes a file in /log.\n";

constexpr const char* first_week = "My first week\n"
                                   "- ask for my own login\n"
                                   "- find the price lists: they are in /shared/sales\n"
                                   "- learn the names of the paper machines\n";

constexpr const char* orders = "14 Feb   40 rolls of kraft paper   Tilbrook Bakery\n"
                               "22 Feb   900 sheets of moss card   Oriel Print Shop\n"
                               " 1 Mar   25 rolls of kraft paper   Tilbrook Bakery\n";

// The file server. Both ways in give the same two rights: read the prices, and write in the
// log folder. No user can write in /shared, so the target file always stays.
sim::Computer file_server() {
    const sim::Folder sales{
        .name = "sales",
        .folders = {},
        .files =
            {
                {.name = "prices-2003.dat", .content = sim::Kilobytes{3100}},
                {.name = "prices-2004.dat", .content = sim::Kilobytes{3600}},
                {.name = "prices-2005.dat", .content = size_of_prices},
                {.name = "orders.txt", .content = orders},
            },
    };
    const sim::Folder machines{
        .name = "machines",
        .folders = {},
        .files =
            {
                {.name = "cutter-plan.dat", .content = sim::Kilobytes{820}},
                {.name = "press-hours.dat", .content = sim::Kilobytes{95}},
            },
    };
    const sim::Folder shared{
        .name = "shared",
        .folders = {machines, sales},
        .files = {{.name = "readme.txt", .content = files_readme}},
    };
    const sim::Folder trainee{
        .name = "trainee",
        .folders = {},
        .files = {{.name = "first-week.txt", .content = first_week}},
    };
    const sim::Folder log{
        .name = "log",
        .folders = {},
        .files =
            {
                {
                    .name = "0303-075512.log",
                    .content = "2005-03-03 07:55:12 login of trainee from 203.0.113.52",
                },
                {
                    .name = "0303-140806.log",
                    .content = "2005-03-03 14:08:06 login of guest from 203.0.113.61",
                },
            },
    };
    return {
        .name = "marrowby-files",
        .address = files_address,
        .root =
            {
                .name = "",
                .folders = {{.name = "home", .folders = {trainee}, .files = {}}, log, shared},
                .files = {},
            },
        .users =
            {
                {
                    .name = "guest",
                    .home = "/shared",
                    .can_read = {"/shared", "/log"},
                    .can_write = {"/log"},
                },
                {
                    .name = "trainee",
                    .home = "/home/trainee",
                    .can_read = {"/home/trainee", "/shared", "/log"},
                    .can_write = {"/home/trainee", "/log"},
                    .password = "watermark",
                },
            },
        .services =
            {
                {.port = weak_port, .name = "ferry", .version = "2.1", .access = sim::Access::weak},
                {
                    .port = login_port,
                    .name = "bolt",
                    .version = "4.2",
                    .access = sim::Access::login,
                },
            },
        .log_folder = "/log",
        .trace = trace_of_files,
        .crossing = place_of_files,
    };
}

sim::Job job() {
    return {
        .title = sim::Key{"job.title"},
        .text = sim::Key{"job.text"},
        .goals =
            {
                {
                    .text = sim::Key{"job.get_prices"},
                    .condition = sim::FileInLoot{"prices-2005.dat"},
                },
                {.text = sim::Key{"job.no_log"}, .condition = sim::NoLogLeft{files_address}},
                {.text = sim::Key{"job.disconnect"}, .condition = sim::NoConnection{}},
            },
    };
}

} // namespace

sim::Mission first_mission() {
    // A Thursday.
    constexpr std::chrono::local_days day{std::chrono::year{2005} / std::chrono::March / 3};
    constexpr std::chrono::local_seconds start = day + 23h + 40min;
    return {
        .laptop = laptop(),
        .others = {web_server(), file_server()},
        .start = start,
        .work = work,
        .job = job(),
    };
}

} // namespace no_route_home::mission
