// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.

// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.

// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.

#pragma once

// The public Shaolink page, served at /page/index.mu. This file is only copy;
// the code that serves it is in Pages.h.
//
// Everything between R"MU( and )MU" is sent as is, in NomadNet's micron markup:
//   > Heading          >> Smaller heading
//   `!bold`!           `*italic`*           `_underline`_
//   `c centres the lines after it, `a goes back to normal
//   `[label`:/page/name.mu]        link to a page on this node
//   `[label`hash:/page/name.mu]    link to a page on another node
// Keep each paragraph on one line: line breaks show up on the page.
// Keep the whole page small (tests/test_shaolink_page.py allows 3 KB), since
// it has to cross LoRa and fit in the board's memory.
static const char SHAOLINK_PAGE[] = R"MU(`c
███████╗██╗  ██╗ █████╗  ██████╗ ██╗     ██╗███╗   ██╗██╗  ██╗
██╔════╝██║  ██║██╔══██╗██╔═══██╗██║     ██║████╗  ██║██║ ██╔╝
███████╗███████║███████║██║   ██║██║     ██║██╔██╗ ██║█████╔╝ 
╚════██║██╔══██║██╔══██║██║   ██║██║     ██║██║╚██╗██║██╔═██╗ 
███████║██║  ██║██║  ██║╚██████╔╝███████╗██║██║ ╚████║██║  ██╗
╚══════╝╚═╝  ╚═╝╚═╝  ╚═╝ ╚═════╝ ╚══════╝╚═╝╚═╝  ╚═══╝╚═╝  ╚═╝
`a

> An off-grid communications network for central Lisbon

In April 2025 the power went out across Iberia and took most of our communications with it. This year people filled the streets over housing. Both times, Lisbon needed a network that doesn't depend on the grid or on the goodwill of corporations or the authorities.

> What it is

Shaolink is a set of small solar- and battery-powered radios on rooftops that pass messages across the city. It runs on Reticulum, an open, cryptographically secure protocol, so there is no company behind it, no account to create, and no way to spy on your messages.

> Who you have to trust

Messages are encrypted from end to end, so the radios that carry them can't read them. They don't even know who they're from.

`!`[Read more about Shaolink`da09740ae9bc2ccb95f7502cd6015500:/page/index.mu]`!

`[Admin`:/page/admin.mu]
)MU";
