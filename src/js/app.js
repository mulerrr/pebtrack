// PebTrack JS Companion — bridges AppMessage from watch to AceTrack HTTP server

var ACETRACK_URL = 'http://localhost:8765';

// Map action codes to action names
var ACTION_NAMES = {
    0: 'p1_point',
    1: 'p2_point',
    2: 'undo'
};

Pebble.addEventListener('ready', function () {
    console.log('[PebTrack JS] Companion ready');
});

Pebble.addEventListener('appmessage', function (e) {
    var action = e.payload['ACTION'];

    if (action === undefined || action === null) {
        console.log('[PebTrack JS] No ACTION in message');
        return;
    }

    var actionName = ACTION_NAMES[action] || 'unknown';
    console.log('[PebTrack JS] Received action: ' + action + ' (' + actionName + ')');

    // Send HTTP POST to AceTrack local server
    var req = new XMLHttpRequest();
    req.open('POST', ACETRACK_URL + '/action', true);
    req.setRequestHeader('Content-Type', 'application/json');

    req.onload = function () {
        if (req.status === 200) {
            try {
                var response = JSON.parse(req.responseText);
                console.log('[PebTrack JS] Response: ' + req.responseText);

                // Send score back to watch if available
                if (response.score) {
                    var msg = {};
                    var points = response.score.points || {};
                    var games = response.score.games || {};
                    var sets = response.score.sets || {};

                    // Convert point strings to integers for AppMessage
                    // Tennis points: "0" -> 0, "15" -> 15, "30" -> 30, "40" -> 40, "Ad" -> 50
                    msg['SCORE_P1'] = pointToInt(points['player1'] || '0');
                    msg['SCORE_P2'] = pointToInt(points['player2'] || '0');
                    msg['GAMES_P1'] = games['player1'] || 0;
                    msg['GAMES_P2'] = games['player2'] || 0;
                    msg['SETS_P1'] = sets['player1'] || 0;
                    msg['SETS_P2'] = sets['player2'] || 0;

                    Pebble.sendAppMessage(msg, function () {
                        console.log('[PebTrack JS] Score sent to watch');
                    }, function (err) {
                        console.log('[PebTrack JS] Failed to send score: ' + JSON.stringify(err));
                    });
                }
            } catch (parseErr) {
                console.log('[PebTrack JS] Parse error: ' + parseErr);
            }
        } else {
            console.log('[PebTrack JS] HTTP error: ' + req.status);
        }
    };

    req.onerror = function () {
        console.log('[PebTrack JS] Request failed - is AceTrack running?');
    };

    req.timeout = 3000;
    req.ontimeout = function () {
        console.log('[PebTrack JS] Request timed out');
    };

    req.send(JSON.stringify({ action: action }));
});

function pointToInt(pointStr) {
    if (pointStr === 'Ad') return 50;
    var n = parseInt(pointStr, 10);
    return isNaN(n) ? 0 : n;
}
