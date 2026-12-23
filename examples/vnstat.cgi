#!/usr/bin/perl -w

# vnstat.cgi -- example cgi for vnStat image output
# copyright (c) 2008-2026 Teemu Toivola <tst at iki dot fi>
#
# based on mailgraph.cgi
# copyright (c) 2000-2007 ETH Zurich
# copyright (c) 2000-2007 David Schweikert <dws@ee.ethz.ch>
# released under the GNU General Public License

package vnStatCGI;
use strict;

# server name in page title
# fill to set, otherwise "hostname" command output is used
my $servername = '';

# temporary directory where to store the images
my $tmp_dir = '/tmp/vnstatcgi';

# location of "vnstati" binary
my $vnstati_cmd = '/usr/bin/vnstati';

# image cache time in minutes, set 0 to disable
my $cachetime = '0';

# shown interfaces, interface specific pages can be accessed directly
# by using /interfacename as suffix for the cgi if the httpd supports PATH_INFO
# for static list, uncomment and update the list
#our @interfaces = ('eth0', 'eth1');

# center images on page instead of left alignment, set 0 to disable
my $aligncenter = '1';

# use large fonts, set 1 to enable
my $largefonts = '0';

# page background color
my $bgcolor = "white";

# use black background and invert image colors when enabled, set 0 to disable,
# set 1 to enable without inverting rx and tx color, set 2 to enable and invert all colors
my $darkmode = '0';

# follow browser or system light/dark theme, set 0 to disable,
# set 1 to enable: dark theme keeps $darkmode when it is 1 and otherwise uses 2,
# light theme forces $darkmode to 0
my $autodarkmode = '1';

# page auto refresh interval in seconds, set 0 to disable
my $pagerefresh = '0';

# interfaces to be shown on the index page when more than one interface exists, regular expression, leave empty to disable filter
my $indexshowninterfaces = '';

# interfaces to be hidden from the index page when more than one interface exists, regular expression, leave empty to disable filter
my $indexhiddeninterfaces = '';

# number of images to show per row on the index page when more than one interface exists, set '0' for auto fit
my $indeximagesperrow = '1';

# image output to use on the index page when more than one interface exists
my $indeximageoutput = 'hs';

# use configuration file defined list lengths instead of hardcoded values on single image pages, set 1 to enable
my $usecfglengthonsingleimagepages = '0';

# cgi script file name for httpd
# fill to override automatic detection
my $scriptname = '';


################ no user configurable settings below this line ################


my $indexshown_re;
my $indexhidden_re;
my $VERSION = "1.23";
my $cssbody = "html { background-color: $bgcolor; color-scheme: light; }\nbody { background-color: $bgcolor; text-align: left; display: block; }";
my $csscommonstyle = "a { text-decoration: underline; }\ntable { border: 0px; border-spacing: 0px; display: inline; }\ntd { vertical-align: top; padding: 0px; }\nimg { border: 0px; vertical-align: top; margin: 4px 4px; }";
my $csscolors = "a:link { color: #b0b0b0; }\na:visited { color: #b0b0b0; }\na:hover { color: #000000; }\nsmall { display: inline; font-size: 8px; color: #cbcbcb; padding: 0px 4px; }";
my $cssthemeswitch = "";
my $metarefresh = "";
my $themeheaders = "";
my $themecookiescript = "";
my $themetogglescript = "\n<script>\n"
	. "function themeSwitchRectsOverlap(a, b) {\n"
	. "\treturn !(a.right <= b.left || a.left >= b.right || a.bottom <= b.top || a.top >= b.bottom);\n"
	. "}\n"
	. "function layoutThemeSwitch() {\n"
	. "\tvar sw = document.getElementById('theme-switch');\n"
	. "\tvar back = document.querySelector('a.image-back');\n"
	. "\tvar pageMsg = document.getElementById('page-message');\n"
	. "\tvar smalls = document.getElementsByTagName('small');\n"
	. "\tvar controls = [];\n"
	. "\tvar content = [];\n"
	. "\tvar contentRects = [];\n"
	. "\tvar i, j, cr, ir, needsPad, maxBottom, minContentTop, pad, docEl, swLeft;\n"
	. "\tif (!sw) {\n"
	. "\t\treturn;\n"
	. "\t}\n"
	. "\tdocument.body.style.paddingTop = '';\n"
	. "\tsw.style.left = '';\n"
	. "\tsw.style.right = '';\n"
	. "\tdocEl = document.documentElement;\n"
	. "\tif (docEl && docEl.scrollWidth > docEl.clientWidth) {\n"
	. "\t\tswLeft = docEl.scrollWidth - 10 - sw.offsetWidth;\n"
	. "\t\tif (swLeft > 0) {\n"
	. "\t\t\tsw.style.left = swLeft + 'px';\n"
	. "\t\t\tsw.style.right = 'auto';\n"
	. "\t\t}\n"
	. "\t}\n"
	. "\tcontrols.push(sw);\n"
	. "\tif (back) {\n"
	. "\t\tcontrols.push(back);\n"
	. "\t}\n"
	. "\tfor (i = 0; i < document.images.length; i++) {\n"
	. "\t\tcontent.push(document.images[i]);\n"
	. "\t}\n"
	. "\tfor (i = 0; i < smalls.length; i++) {\n"
	. "\t\tcontent.push(smalls[i]);\n"
	. "\t}\n"
	. "\tif (pageMsg) {\n"
	. "\t\tcontent.push(pageMsg);\n"
	. "\t}\n"
	. "\tneedsPad = 0;\n"
	. "\tmaxBottom = 0;\n"
	. "\tminContentTop = Infinity;\n"
	. "\tfor (j = 0; j < content.length; j++) {\n"
	. "\t\tir = content[j].getBoundingClientRect();\n"
	. "\t\tif (ir.width && ir.height) {\n"
	. "\t\t\tcontentRects.push(ir);\n"
	. "\t\t\tif (ir.top < minContentTop) {\n"
	. "\t\t\t\tminContentTop = ir.top;\n"
	. "\t\t\t}\n"
	. "\t\t}\n"
	. "\t}\n"
	. "\tfor (i = 0; i < controls.length; i++) {\n"
	. "\t\tcr = controls[i].getBoundingClientRect();\n"
	. "\t\tif (cr.bottom > maxBottom) {\n"
	. "\t\t\tmaxBottom = cr.bottom;\n"
	. "\t\t}\n"
	. "\t\tfor (j = 0; j < contentRects.length; j++) {\n"
	. "\t\t\tif (themeSwitchRectsOverlap(cr, contentRects[j])) {\n"
	. "\t\t\t\tneedsPad = 1;\n"
	. "\t\t\t}\n"
	. "\t\t}\n"
	. "\t}\n"
	. "\tif (needsPad && minContentTop !== Infinity) {\n"
	. "\t\tpad = Math.ceil(maxBottom + 4 - minContentTop);\n"
	. "\t\tif (pad > 0) {\n"
	. "\t\t\tdocument.body.style.paddingTop = pad + 'px';\n"
	. "\t\t}\n"
	. "\t}\n"
	. "}\n"
	. "document.addEventListener('DOMContentLoaded', function () {\n"
	. "\tvar sw = document.getElementById('theme-switch');\n"
	. "\tvar i;\n"
	. "\tif (!sw) {\n"
	. "\t\treturn;\n"
	. "\t}\n"
	. "\tsw.addEventListener('click', function () {\n"
	. "\t\tvar next = sw.getAttribute('aria-checked') === 'true' ? 'light' : 'dark';\n"
	. "\t\tdocument.cookie = 'vnstat_theme=' + next + '; Path=/; Max-Age=31536000; SameSite=Lax';\n"
	. "\t\tlocation.reload();\n"
	. "\t});\n"
	. "\tlayoutThemeSwitch();\n"
	. "\tfor (i = 0; i < document.images.length; i++) {\n"
	. "\t\tdocument.images[i].addEventListener('load', layoutThemeSwitch);\n"
	. "\t\tdocument.images[i].addEventListener('error', layoutThemeSwitch);\n"
	. "\t}\n"
	. "\twindow.addEventListener('resize', layoutThemeSwitch);\n"
	. "});\n"
	. "</script>";

sub client_color_scheme
{
	if (defined $ENV{HTTP_SEC_CH_PREFERS_COLOR_SCHEME}) {
		my $hint = lc($ENV{HTTP_SEC_CH_PREFERS_COLOR_SCHEME});
		if ($hint eq 'dark' or $hint eq 'light') {
			return ($hint, 1);
		}
	}
	if (defined $ENV{HTTP_COOKIE} and $ENV{HTTP_COOKIE} =~ /(?:^|;\s*)vnstat_color_scheme=(dark|light)(?:;|$)/) {
		return ($1, 0);
	}
	return ('', 0);
}

my $configured_darkmode = $darkmode;
my $themeoverride = '';
if (defined $ENV{HTTP_COOKIE} and $ENV{HTTP_COOKIE} =~ /(?:^|;\s*)vnstat_theme=(dark|light)(?:;|$)/) {
	$themeoverride = $1;
}

if ($themeoverride eq 'dark') {
	if ($configured_darkmode != '1') {
		$darkmode = '2';
	}
} elsif ($themeoverride eq 'light') {
	$darkmode = '0';
} elsif ($autodarkmode == '1') {
	my ($colorscheme, $colorschemefromhint) = client_color_scheme();
	if ($colorscheme eq 'dark') {
		if ($darkmode != '1') {
			$darkmode = '2';
		}
	} elsif ($colorscheme eq 'light') {
		$darkmode = '0';
	}

	if ($colorschemefromhint == 0) {
		$themecookiescript = "\n<script>\n"
			. "(function () {\n"
			. "\tvar want = window.matchMedia('(prefers-color-scheme: dark)').matches ? 'dark' : 'light';\n"
			. "\tvar detected = '$colorscheme';\n"
			. "\tif (detected !== want) {\n"
			. "\t\tdocument.cookie = 'vnstat_color_scheme=' + want + '; Path=/; SameSite=Lax';\n"
			. "\t\tif (document.cookie.indexOf('vnstat_color_scheme=' + want) !== -1) {\n"
			. "\t\t\tlocation.reload();\n"
			. "\t\t}\n"
			. "\t}\n"
			. "\twindow.matchMedia('(prefers-color-scheme: dark)').addEventListener('change', function (e) {\n"
			. "\t\tdocument.cookie = 'vnstat_color_scheme=' + (e.matches ? 'dark' : 'light') + '; Path=/; SameSite=Lax';\n"
			. "\t\tlocation.reload();\n"
			. "\t});\n"
			. "})();\n"
			. "</script>";
	}
}

if ($autodarkmode == '1') {
	$themeheaders = "Accept-CH: Sec-CH-Prefers-Color-Scheme\nCritical-CH: Sec-CH-Prefers-Color-Scheme\nVary: Sec-CH-Prefers-Color-Scheme\n";
}

my $switch_track = "#e6e6e6";
my $switch_border = "#c8c8c8";
my $switch_thumb = "#ffffff";
my $switch_icon = "#1a1a1a";
my $switch_focus = "#1a1a1a";
my $switch_shadow = "0 1px 2px rgba(0, 0, 0, 0.28)";

if ($darkmode == '1' or $darkmode == '2') {
	$bgcolor = "black";
	$cssbody = "html { background-color: $bgcolor; color-scheme: dark; }\nbody { background-color: $bgcolor; text-align: left; display: block; }";
	$csscolors = "a:link { color: #707070; }\na:visited { color: #707070; }\na:hover { color: #ffffff; }\nsmall { display: inline; font-size: 8px; color: #606060; padding: 0px 4px; }";
	$switch_track = "#242424";
	$switch_border = "#3a3a3a";
	$switch_thumb = "#3c3c3c";
	$switch_icon = "#c8c8c8";
	$switch_focus = "#a0a0a0";
	$switch_shadow = "none";
}

$cssthemeswitch = "button.theme-switch { position: absolute; top: 10px; right: 10px; z-index: 2; width: 52px; height: 28px; margin: 0; padding: 0; border: 1px solid $switch_border; border-radius: 999px; background: $switch_track; color: $switch_icon; cursor: pointer; box-sizing: border-box; appearance: none; -webkit-appearance: none; }\n"
	. "button.theme-switch:focus-visible { outline: 2px solid $switch_focus; outline-offset: 2px; }\n"
	. "button.theme-switch .theme-switch-thumb { position: absolute; top: 2px; left: 2px; z-index: 0; width: 22px; height: 22px; border-radius: 50%; background: $switch_thumb; box-shadow: $switch_shadow; }\n"
	. "button.theme-switch[aria-checked=true] .theme-switch-thumb { left: 26px; }\n"
	. "button.theme-switch .theme-switch-sun, button.theme-switch .theme-switch-moon { position: absolute; top: 6px; z-index: 1; width: 14px; height: 14px; pointer-events: none; }\n"
	. "button.theme-switch .theme-switch-sun { left: 6px; }\n"
	. "button.theme-switch .theme-switch-moon { left: 30px; }\n"
	. "button.theme-switch[aria-checked=false] .theme-switch-moon, button.theme-switch[aria-checked=true] .theme-switch-sun { display: none; }\n"
	. "button.theme-switch svg { display: block; width: 14px; height: 14px; }\n"
	. "a.image-back { position: absolute; top: 10px; left: 10px; z-index: 2; display: flex; align-items: center; justify-content: center; width: 28px; height: 28px; margin: 0; padding: 0; border: 1px solid $switch_border; border-radius: 999px; background: $switch_track; color: $switch_icon; box-sizing: border-box; text-decoration: none; }\n"
	. "a.image-back:link, a.image-back:visited, a.image-back:hover { color: $switch_icon; text-decoration: none; }\n"
	. "a.image-back:focus-visible { outline: 2px solid $switch_focus; outline-offset: 2px; }\n"
	. "a.image-back svg { display: block; width: 14px; height: 14px; }\n";

sub run_command
{
	my @cmd = @_;
	my $stdout = '';
	my $stderr = '';

	pipe(my $err_read, my $err_write) or return ('', $!, -1);
	my $pid = open(my $out, "-|");
	if (!defined $pid) {
		close $err_read;
		close $err_write;
		return ('', $!, -1);
	}
	if ($pid == 0) {
		close $err_read;
		open(STDERR, ">&", $err_write) or exit 127;
		close $err_write;
		exec {$cmd[0]} @cmd or exit 127;
	}
	close $err_write;
	binmode $out;
	binmode $err_read;
	{
		local $/;
		$stdout = <$out>;
		$stderr = <$err_read>;
	}
	$stdout = '' unless defined $stdout;
	$stderr = '' unless defined $stderr;
	close $out;
	my $status = $?;
	close $err_read;
	return ($stdout, $stderr, $status);
}

sub one_line
{
	my ($text) = @_;
	return '' unless defined $text;
	$text =~ s/\s+/ /g;
	$text =~ s/^ //;
	$text =~ s/ $//;
	return $text;
}

sub html_escape
{
	my ($text) = @_;
	return '' unless defined $text;
	$text =~ s/&/&amp;/g;
	$text =~ s/"/&quot;/g;
	$text =~ s/</&lt;/g;
	$text =~ s/>/&gt;/g;
	return $text;
}

sub plain_escape
{
	my ($text) = @_;
	return '' unless defined $text;
	$text =~ s/\r/\\r/g;
	$text =~ s/\n/\\n/g;
	return $text;
}

sub graph
{
	my ($interface, $file, $param) = @_;

	my $fontparam = '--small';
	if ($largefonts == '1') {
		$fontparam = '--large';
	}
	$fontparam .= ' --common-width';

	if (defined $interface and defined $file and defined $param) {
		my @args = (
			$vnstati_cmd, "-i", $interface, "-c", $cachetime,
			split(/\s+/, $param),
			split(/\s+/, $fontparam),
			"--invert-colors", $darkmode, "-o", $file
		);
		return run_command(@args);
	}
	show_error("ERROR: invalid input");
}

sub command_failed
{
	my ($stderr) = @_;
	my $detail = one_line($stderr);
	if (length($detail)) {
		show_error("ERROR: command failed: $detail");
	}
	show_error("ERROR: command failed");
}

sub send_image
{
	my ($file, $output, $stderr, $status) = @_;

	if ($file ne '-') {
		if ($status != 0) {
			command_failed($stderr);
		}

		open(my $IMG_FILE, "<:raw", $file) or show_error("ERROR: can't find $file");

		my $signature;
		my $siglen = read($IMG_FILE, $signature, 8);
		if (!defined $siglen || $siglen != 8 || $signature !~ /^\x89PNG\r\n\x1a\n/) {
			close $IMG_FILE;
			command_failed($stderr);
		}

		my @imgstat = stat($IMG_FILE);
		print "Content-type: image/png\n";
		print "Content-length: ".$imgstat[7]."\n";
		print image_cache_control($imgstat[9]);
		print "\n";
		binmode STDOUT;
		print $signature;
		my $data;
		print $data while read($IMG_FILE, $data, 16384)>0;
		close $IMG_FILE;
	} else {
		if ($status != 0 || !defined $output || $output !~ /^\x89PNG\r\n\x1a\n/) {
			command_failed($stderr);
		}

		print "Content-type: image/png\n";
		print "Content-length: ".(length($output))."\n";
		print image_cache_control();
		print "\n";
		binmode STDOUT;
		print $output;
	}
}

sub image_cache_control
{
	my ($mtime) = @_;

	if ($cachetime == 0) {
		return "Cache-Control: no-store\n";
	}

	my $window = $cachetime * 60;
	my $max_age = $window;
	if (defined $mtime) {
		$max_age = $window - (time() - $mtime);
	}
	if ($max_age < 0) {
		$max_age = 0;
	} elsif ($max_age > $window) {
		$max_age = $window;
	}
	return "Cache-Control: max-age=".int($max_age)."\n";
}

sub ensure_cache_dir
{
	my @st = lstat($tmp_dir);
	if (!@st) {
		mkdir $tmp_dir, 0700 or show_error("ERROR: failed to create cache directory: $!");
		@st = lstat($tmp_dir);
		if (!@st) {
			show_error("ERROR: failed to create cache directory: $!");
		}
	}
	if (-l _) {
		show_error("ERROR: cache directory is a symlink");
	}
	if (!-d _) {
		show_error("ERROR: cache path is not a directory");
	}
	if ($st[4] != $>) {
		show_error("ERROR: cache directory is owned by another user");
	}
	if (($st[2] & oct('07777')) != oct('0700')) {
		chmod 0700, $tmp_dir or show_error("ERROR: failed to set cache directory mode: $!");
	}
}

sub cache_file
{
	my ($interface, $kind) = @_;
	my $safe = $interface;
	$safe =~ s/([^A-Za-z0-9._-])/sprintf("%%%02X", ord($1))/ge;
	return "$tmp_dir/vnstat_${safe}_${kind}_dm${darkmode}.png";
}

sub handle_image
{
	my ($interface, $file, $param) = @_;

	if ($cachetime == '0') {
		$file = '-';
	}

	my ($output, $stderr, $status) = graph($interface, $file, $param);
	send_image($file, $output, $stderr, $status);
}

sub show_error
{
	my ($error_msg, $status) = @_;
	$status = "500 Internal Server Error" unless defined $status;
	plain_response($status, $error_msg);
}

sub plain_response
{
	my ($status, $message) = @_;

	if (defined $status) {
		print "Status: $status\n";
	}
	print "Content-Type: text/plain\n";
	print "Cache-Control: private, no-cache\n\n$message\n";
	exit 0;
}

sub interface_by_index
{
	my ($index, $interfaces) = @_;
	if ($index > $#$interfaces) {
		show_error("ERROR: no such interface", "404 Not Found");
	}
	return $interfaces->[$index];
}

sub load_interface_list
{
	open(my $iflist, "-|", $vnstati_cmd, "--dbiflist", "1")
		or plain_response("500 Internal Server Error", "Failed to list interfaces.");
	my @lines = <$iflist>;
	close $iflist;
	my $failed = ($? != 0);
	chomp @lines;
	@lines = grep { length $_ } @lines;
	if ($failed or grep { /^Error:/ } @lines) {
		plain_response("500 Internal Server Error", "Failed to list interfaces.");
	}
	return @lines;
}

sub print_empty_database_html
{
	print_html_headers();
	my $title_server = html_escape($servername);

	print <<HEADER;
<!DOCTYPE html>
<html>
<head>
<meta http-equiv="Content-Type" content="text/html; charset=utf-8">$metarefresh
<meta name="generator" content="vnstat.cgi $VERSION">$themecookiescript$themetogglescript
<title>Traffic Statistics for $title_server</title>
<style>
<!--
$csscommonstyle
$csscolors
$cssbody
$cssthemeswitch
-->
</style>
</head>
HEADER
	print "<body>\n";
	print theme_switch_html();
	print "<br>\n";
	print "<span id=\"page-message\">Database is empty.</span>\n";
	print "</body>\n</html>\n";
}

sub print_html_headers
{
	print "Content-Type: text/html\n";
	print $themeheaders;
	print "Vary: Cookie\n";
	print "Cache-Control: private, no-cache\n";
	print "\n";
}

sub image_query
{
	my ($query) = @_;

	return html_escape($scriptname) . "?${query}&dm=${darkmode}";
}

sub page_query
{
	my ($query) = @_;

	return html_escape($scriptname) . "?${query}";
}

sub theme_switch_html
{
	my $checked = 'false';
	if ($darkmode == '1' or $darkmode == '2') {
		$checked = 'true';
	}

	my $sun = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" aria-hidden="true"><circle cx="12" cy="12" r="4"></circle><path d="M12 2v2M12 20v2M4.93 4.93l1.41 1.41M17.66 17.66l1.41 1.41M2 12h2M20 12h2M4.93 19.07l1.41-1.41M17.66 6.34l1.41-1.41"></path></svg>';
	my $moon = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="currentColor" aria-hidden="true"><path d="M21 12.79A9 9 0 1 1 11.21 3 7 7 0 0 0 21 12.79z"></path></svg>';

	return "<button type=\"button\" id=\"theme-switch\" class=\"theme-switch\" role=\"switch\" aria-checked=\"$checked\" aria-label=\"Dark mode\">"
		. "<span class=\"theme-switch-sun\" aria-hidden=\"true\">$sun</span>"
		. "<span class=\"theme-switch-moon\" aria-hidden=\"true\">$moon</span>"
		. "<span class=\"theme-switch-thumb\" aria-hidden=\"true\"></span>"
		. "</button>\n";
}

sub print_interface_list_html
{
	my @interfaces = @vnStatCGI::interfaces;
	my $title_server = html_escape($servername);

	print_html_headers();

	print <<HEADER;
<!DOCTYPE html>
<html>
<head>
<meta http-equiv="Content-Type" content="text/html; charset=utf-8">$metarefresh
<meta name="generator" content="vnstat.cgi $VERSION">$themecookiescript$themetogglescript
<title>Traffic Statistics for $title_server</title>
<style>
<!--
$csscommonstyle
$csscolors
$cssbody
$cssthemeswitch
-->
</style>
</head>
HEADER
	print "<body>\n";
	print theme_switch_html();
	print "<br>\n";
	my $interfacesshown = 0;
	my $lineended = 0;
	for my $i (0..$#interfaces) {
		if (defined $indexshown_re && $interfaces[${i}] !~ $indexshown_re) {
			next;
		}
		if (defined $indexhidden_re && $interfaces[${i}] =~ $indexhidden_re) {
			next;
		}
		print "<a href=\"" . page_query("${i}-f") . "\"><img src=\"" . image_query("${i}-$indeximageoutput") . "\" alt=\"" . html_escape($interfaces[$i]) . "\"></a>";
		$interfacesshown++;
		if ($indeximagesperrow > 0 && $interfacesshown % $indeximagesperrow == 0) {
			print "<br>\n";
			$lineended = 1;
		} else {
			$lineended = 0;
		}
	}
	if (!$lineended) {
		print "<br>\n";
	}

	print <<FOOTER;
<small>Images generated using <a href="https://humdi.net/vnstat/">vnStat</a> image output.</small><br>
</body>
</html>
FOOTER
}

sub print_single_interface_html
{
	my ($interface) = @_;
	my @interfaces = @vnStatCGI::interfaces;
	my $title_server = html_escape($servername);
	my $iface_name = html_escape($interfaces[$interface]);

	print_html_headers();

	print <<HEADER;
<!DOCTYPE html>
<html>
<head>
<meta http-equiv="Content-Type" content="text/html; charset=utf-8">$metarefresh
<meta name="generator" content="vnstat.cgi $VERSION">$themecookiescript$themetogglescript
<title>Traffic Statistics for $title_server - $iface_name</title>
<style>
<!--
$csscommonstyle
$csscolors
$cssbody
$cssthemeswitch
-->
</style>
</head>
HEADER
	print "<body>\n";
	print theme_switch_html();
	print "<br>\n";
	print "<table>\n<tr><td>\n";
	print "<img src=\"" . image_query("${interface}-s") . "\" alt=\"$iface_name summary\"><br>\n";
	print "<a href=\"" . page_query("s-${interface}-d-l") . "\"><img src=\"" . image_query("${interface}-d") . "\" alt=\"$iface_name daily\"></a><br>\n";
	print "<a href=\"" . page_query("s-${interface}-t-l") . "\"><img src=\"" . image_query("${interface}-t") . "\" alt=\"$iface_name top 10\"></a><br>\n";
	print "</td><td>\n";
	print "<a href=\"" . page_query("s-${interface}-h") . "\"><img src=\"" . image_query("${interface}-hg") . "\" alt=\"$iface_name hourly\"></a><br>\n";
	print "<a href=\"" . page_query("s-${interface}-5") . "\"><img src=\"" . image_query("${interface}-5g") . "\" alt=\"$iface_name 5 minute\"></a><br>\n";
	print "<a href=\"" . page_query("s-${interface}-m-l") . "\"><img src=\"" . image_query("${interface}-m") . "\" alt=\"$iface_name monthly\"></a><br>\n";
	print "<a href=\"" . page_query("s-${interface}-y-l") . "\"><img src=\"" . image_query("${interface}-y") . "\" alt=\"$iface_name yearly\"></a><br>\n";
	print "</td></tr>\n</table>\n";

	print <<FOOTER;
<br>
<small>Images generated using <a href="https://humdi.net/vnstat/">vnStat</a> image output.</small><br>
</body>
</html>
FOOTER
}

sub print_single_image_html
{
	my ($image) = @_;
	my $interface = "-1";
	my $content = "";
	my @interfaces = @vnStatCGI::interfaces;

	if ($image =~ /^(\d+)-/) {
		$interface = $1;
	} else {
		show_error("ERROR: invalid query", "400 Bad Request");
	}

	if ($interface > $#interfaces) {
		show_error("ERROR: no such interface", "404 Not Found");
	}

	if ($image =~ /^\d+-(5g|5)$/) {
		$content = "5 Minute";
	} elsif ($image =~ /^\d+-(hsh|hs5|hs|hg|h)$/) {
		$content = "Hourly";
	} elsif ($image =~ /^\d+-(d-l|d)$/) {
		$content = "Daily";
	} elsif ($image =~ /^\d+-(m-l|m)$/) {
		$content = "Monthly";
	} elsif ($image =~ /^\d+-(y-l|y)$/) {
		$content = "Yearly";
	} elsif ($image =~ /^\d+-(t-l|t)$/) {
		$content = "Daily Top";
	} elsif ($image =~ /^\d+-(vs5|vsh|vs|s)$/) {
		$content = "Summary";
	} elsif ($image =~ /^\d+-95rx$/) {
		$content = "95th RX";
	} elsif ($image =~ /^\d+-95tx$/) {
		$content = "95th TX";
	} elsif ($image =~ /^\d+-95total$/) {
		$content = "95th Total";
	} else {
		show_error("ERROR: invalid query type", "400 Bad Request");
	}

	my $title_server = html_escape($servername);
	my $iface_name = html_escape($interfaces[$interface]);

	print_html_headers();

	print <<HEADER;
<!DOCTYPE html>
<html>
<head>
<meta http-equiv="Content-Type" content="text/html; charset=utf-8">$metarefresh
<meta name="generator" content="vnstat.cgi $VERSION">$themecookiescript$themetogglescript
<title>$content Traffic Statistics for $title_server - $iface_name</title>
<style>
<!--
$csscommonstyle
$csscolors
$cssbody
$cssthemeswitch
-->
</style>
</head>
HEADER
	print "<body>\n";
	print theme_switch_html();
	print "<a href=\"" . page_query("${interface}-f") . "\" class=\"image-back\" aria-label=\"Back to summary\">"
		. "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 24 24\" fill=\"none\" stroke=\"currentColor\" stroke-width=\"2\" stroke-linecap=\"round\" stroke-linejoin=\"round\" aria-hidden=\"true\"><path d=\"M19 12H5M12 19l-7-7 7-7\"></path></svg>"
		. "</a>\n";
	print "<br>\n";
	print "<table>\n<tr><td>\n";
	print "<img src=\"" . image_query($image) . "\" alt=\"$iface_name ", lc($content), "\">\n";
	print "</td></tr>\n</table>\n";

	print <<FOOTER;
<br>
<small>Image generated using <a href="https://humdi.net/vnstat/">vnStat</a> image output.</small><br>
</body>
</html>
FOOTER
}

sub compile_index_filter
{
	my ($pattern, $setting) = @_;
	return unless length $pattern;
	if ($pattern =~ /\(\?\??\{/) {
		show_error("ERROR: invalid \$$setting regular expression: code execution groups are not allowed");
	}
	my $re = eval { qr/$pattern/ };
	if ($@) {
		show_error("ERROR: invalid \$$setting regular expression: " . one_line($@));
	}
	return $re;
}

sub main
{
	$indexshown_re = compile_index_filter($indexshowninterfaces, 'indexshowninterfaces');
	$indexhidden_re = compile_index_filter($indexhiddeninterfaces, 'indexhiddeninterfaces');

	if (length($scriptname) == 0) {
		if (defined $ENV{REQUEST_URI}) {
			($scriptname) = split(/\?/, $ENV{REQUEST_URI});
		} else {
			($scriptname) = $ENV{SCRIPT_NAME} =~ /([^\/]*)$/;
		}
		if ($scriptname =~ /\/$/) {
			$scriptname = '';
		}
	}

	if (!@vnStatCGI::interfaces) {
		@vnStatCGI::interfaces = load_interface_list();
	}
	chomp @vnStatCGI::interfaces;
	my @interfaces = @vnStatCGI::interfaces;

	if (length($servername) == 0) {
		($servername) = run_command('hostname');
		chomp $servername;
	}

	if ($aligncenter != '0') {
		my $cssscheme = "light";
		if ($darkmode == '1' or $darkmode == '2') {
			$cssscheme = "dark";
		}
		$cssbody = "html { background-color: $bgcolor; color-scheme: $cssscheme; }\nbody { background-color: $bgcolor; text-align: center; display: block; }";
	}

	if ($pagerefresh != '0') {
		$metarefresh = "\n<meta http-equiv=\"refresh\" content=\"$pagerefresh\">";
	}

	if ($cachetime != '0') {
		ensure_cache_dir();
	}

	if (scalar @interfaces == 0) {
		print_empty_database_html();
		return;
	}

	my $query = $ENV{QUERY_STRING};
	my $listlength = '';
	if (defined $query and $query =~ /\S/) {
		if ($query =~ s/&dm=([012])$//) {
			my $dm = $1;
			if ($query =~ /^\d+-/ and $query !~ /^\d+-f$/) {
				$darkmode = $dm;
			}
		}
		if ($query =~ /^(\d+)-s$/) {
			my $iface = interface_by_index($1, \@interfaces);
			handle_image($iface, cache_file($iface, "s"), "-s");
		}
		elsif ($query =~ /^(\d+)-hs$/) {
			my $iface = interface_by_index($1, \@interfaces);
			handle_image($iface, cache_file($iface, "hs"), "-hs");
		}
		elsif ($query =~ /^(\d+)-hsh$/) {
			my $iface = interface_by_index($1, \@interfaces);
			handle_image($iface, cache_file($iface, "hsh"), "-hs 0");
		}
		elsif ($query =~ /^(\d+)-hs5$/) {
			my $iface = interface_by_index($1, \@interfaces);
			handle_image($iface, cache_file($iface, "hs5"), "-hs 1");
		}
		elsif ($query =~ /^(\d+)-vs$/) {
			my $iface = interface_by_index($1, \@interfaces);
			handle_image($iface, cache_file($iface, "vs"), "-vs");
		}
		elsif ($query =~ /^(\d+)-vsh$/) {
			my $iface = interface_by_index($1, \@interfaces);
			handle_image($iface, cache_file($iface, "vsh"), "-vs 0");
		}
		elsif ($query =~ /^(\d+)-vs5$/) {
			my $iface = interface_by_index($1, \@interfaces);
			handle_image($iface, cache_file($iface, "vs5"), "-vs 1");
		}
		elsif ($query =~ /^(\d+)-d$/) {
			my $iface = interface_by_index($1, \@interfaces);
			handle_image($iface, cache_file($iface, "d"), "-d 30");
		}
		elsif ($query =~ /^(\d+)-d-l$/) {
			if ($usecfglengthonsingleimagepages == '0') {
				$listlength = '60';
			}
			my $iface = interface_by_index($1, \@interfaces);
			handle_image($iface, cache_file($iface, "d_l"), "-d $listlength");
		}
		elsif ($query =~ /^(\d+)-m$/) {
			my $iface = interface_by_index($1, \@interfaces);
			handle_image($iface, cache_file($iface, "m"), "-m 12");
		}
		elsif ($query =~ /^(\d+)-m-l$/) {
			if ($usecfglengthonsingleimagepages == '0') {
				$listlength = '24';
			}
			my $iface = interface_by_index($1, \@interfaces);
			handle_image($iface, cache_file($iface, "m_l"), "-m $listlength");
		}
		elsif ($query =~ /^(\d+)-t$/) {
			my $iface = interface_by_index($1, \@interfaces);
			handle_image($iface, cache_file($iface, "t"), "-t 10");
		}
		elsif ($query =~ /^(\d+)-t-l$/) {
			if ($usecfglengthonsingleimagepages == '0') {
				$listlength = '20';
			}
			my $iface = interface_by_index($1, \@interfaces);
			handle_image($iface, cache_file($iface, "t_l"), "-t $listlength");
		}
		elsif ($query =~ /^(\d+)-h$/) {
			if ($usecfglengthonsingleimagepages == '0') {
				$listlength = '48';
			}
			my $iface = interface_by_index($1, \@interfaces);
			handle_image($iface, cache_file($iface, "h"), "-h $listlength");
		}
		elsif ($query =~ /^(\d+)-hg$/) {
			my $iface = interface_by_index($1, \@interfaces);
			handle_image($iface, cache_file($iface, "hg"), "-hg");
		}
		elsif ($query =~ /^(\d+)-5$/) {
			if ($usecfglengthonsingleimagepages == '0') {
				$listlength = '60';
			}
			my $iface = interface_by_index($1, \@interfaces);
			handle_image($iface, cache_file($iface, "5"), "-5 $listlength");
		}
		elsif ($query =~ /^(\d+)-5g$/) {
			my $iface = interface_by_index($1, \@interfaces);
			handle_image($iface, cache_file($iface, "5g"), "-5g");
		}
		elsif ($query =~ /^(\d+)-y$/) {
			my $iface = interface_by_index($1, \@interfaces);
			handle_image($iface, cache_file($iface, "y"), "-y 5");
		}
		elsif ($query =~ /^(\d+)-y-l$/) {
			if ($usecfglengthonsingleimagepages == '0') {
				$listlength = '0';
			}
			my $iface = interface_by_index($1, \@interfaces);
			handle_image($iface, cache_file($iface, "y_l"), "-y $listlength");
		}
		elsif ($query =~ /^(\d+)-95rx$/) {
			my $iface = interface_by_index($1, \@interfaces);
			handle_image($iface, cache_file($iface, "95rx"), "--95th 0");
		}
		elsif ($query =~ /^(\d+)-95tx$/) {
			my $iface = interface_by_index($1, \@interfaces);
			handle_image($iface, cache_file($iface, "95tx"), "--95th 1");
		}
		elsif ($query =~ /^(\d+)-95total$/) {
			my $iface = interface_by_index($1, \@interfaces);
			handle_image($iface, cache_file($iface, "95total"), "--95th 2");
		}
		elsif ($query =~ /^(\d+)-f$/) {
			interface_by_index($1, \@interfaces);
			print_single_interface_html($1);
		}
		elsif ($query =~ /^s-(\d+)-(hsh|hs5|hs|hg|h|vs5|vsh|vs|d-l|d|m-l|m|t-l|t|5g|5|y-l|y|95rx|95tx|95total|s)$/) {
			interface_by_index($1, \@interfaces);
			print_single_image_html("$1-$2");
		}
		else {
			show_error("ERROR: invalid argument", "400 Bad Request");
		}
	}
	else {
		my $html_shown = 0;
		if (defined $ENV{PATH_INFO}) {
			my @fields = split(/\//, $ENV{PATH_INFO});
			my $interface = '';
			if (@fields and defined $fields[-1]) {
				$interface = $fields[-1];
			}
			if (length $interface) {
				for my $i (0..$#interfaces) {
					if ($interfaces[${i}] eq $interface) {
						print_single_interface_html($i);
						$html_shown = 1;
						last;
					}
				}
				if ($html_shown == 0) {
					show_error("ERROR: no such interface: " . plain_escape($interface), "404 Not Found");
				}
			}
		}

		if ($html_shown == 0 and scalar @interfaces == 1) {
			print_single_interface_html(0);
		}
		elsif ($html_shown == 0) {
			print_interface_list_html();
		}
	}
}

main();
