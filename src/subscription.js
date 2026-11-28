// iCalendar data remains an argument to this parser. It is never JavaScript source.
function readCalendar(raw, from, until, detailed) {
    var root = new ICAL.Component(ICAL.parse(raw));
    if (root.name !== 'vcalendar') throw Error('calendar');
    root.getAllSubcomponents('vtimezone').forEach(function(zone) {
        var id=zone.getFirstPropertyValue('tzid');
        if(id) ICAL.TimezoneService.register(id,new ICAL.Timezone(zone));
    });
    var masters=[], overrides={}, found=[], seen={};
    function text(e) {return String(e.summary || 'رویداد شخصی').replace(/[\x00-\x1f\x7f]+/g,' ').slice(0,220);}
    function id(t){return t.toString();}
    function civil(t,zone) {
        var u=Date.UTC(t.year,t.month-1,t.day,t.hour,t.minute,t.second)/1000;
        if(t.isDate || (!zone && t.zone===ICAL.Timezone.localTimezone))
            return new Date(t.year,t.month-1,t.day,t.hour,t.minute,t.second).valueOf()/1000;
        if(t.zone && t.zone!==ICAL.Timezone.localTimezone)return t.toUnixTime();
        if(zone==='UTC'||zone==='Etc/UTC')return u;
        if(!Object.prototype.hasOwnProperty.call(TZDATA[0],zone))throw Error('timezone');
        var table=TZDATA[1][TZDATA[0][zone]];
        function offset(at) {
            var lo=0,hi=table.length/2;
            while(hi-lo>1){var m=Math.floor((lo+hi)/2);if(table[m*2]<=at)lo=m;else hi=m;}
            return table[lo*2+1];
        }
        return u-offset(u-offset(u));
    }
    function zone(e,key) {
        var p=e.component.getFirstProperty(key);
        return p && p.getParameter('tzid');
    }
    function include(e,start,end) {
        if(e.component.getFirstPropertyValue('status')==='CANCELLED')return;
        var a=civil(start,zone(e,'dtstart')),b=civil(end,zone(e,'dtend')||zone(e,'dtstart'));
        if(a>=until || (b>a ? b<=from : a<from))return;
        var key='$'+e.uid+'|'+a;
        if(!seen[key]){seen[key]=1;found.push([a,text(e),b,start.isDate]);}
    }
    root.getAllSubcomponents('vevent').forEach(function(c){
        var e=new ICAL.Event(c);
        if(e.isRecurrenceException()){
            var k='$'+e.uid;
            (overrides[k]||(overrides[k]={}))[id(e.recurrenceId)]=e;
            if(c.getFirstProperty('dtstart')) include(e,e.startDate,e.endDate);
        }else masters.push(e);
    });
    masters.forEach(function(e){
        if(!e.component.getFirstProperty('dtstart')||e.component.getFirstPropertyValue('status')==='CANCELLED')return;
        var exceptions=overrides['$'+e.uid]||{};
        if(!e.isRecurring()){if(!exceptions[id(e.startDate)])include(e,e.startDate,e.endDate);return;}
        var it=e.iterator(),n,t=0;
        while((n=it.next())){
            if(++t>100000)throw Error('recurrence limit');
            if(civil(n,zone(e,'dtstart'))>=until)break;
            if(exceptions[id(n)])continue;
            var end=n.clone();end.addDuration(e.duration);include(e,n,end);
        }
    });
    found.sort(function(a,b){return a[0]-b[0];});
    return found.map(function(item){return detailed ? [item[0],item[2],item[3]?1:0,item[1]].join("\t") : item[1];}).join('\n');
}
