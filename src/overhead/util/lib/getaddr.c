/* ********************************************************************** *\
 *         Copyright IBM Corporation 1988,1991 - All Rights Reserved      *
 *        For full copyright information see:'andrew/config/COPYRITE'     *
\* ********************************************************************** */

/*
	$Disclaimer: 
 * Permission to use, copy, modify, and distribute this software and its 
 * documentation for any purpose is hereby granted without fee, 
 * provided that the above copyright notice appear in all copies and that 
 * both that copyright notice, this permission notice, and the following 
 * disclaimer appear in supporting documentation, and that the names of 
 * IBM, Carnegie Mellon University, and other copyright holders, not be 
 * used in advertising or publicity pertaining to distribution of the software 
 * without specific, written prior permission.
 * 
 * IBM, CARNEGIE MELLON UNIVERSITY, AND THE OTHER COPYRIGHT HOLDERS 
 * DISCLAIM ALL WARRANTIES WITH REGARD TO THIS SOFTWARE, INCLUDING 
 * ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS.  IN NO EVENT 
 * SHALL IBM, CARNEGIE MELLON UNIVERSITY, OR ANY OTHER COPYRIGHT HOLDER 
 * BE LIABLE FOR ANY SPECIAL, INDIRECT OR CONSEQUENTIAL DAMAGES OR ANY 
 * DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, 
 * WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS 
 * ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE 
 * OF THIS SOFTWARE.
 *  $
*/

#ifndef NORCSID
#define NORCSID
static char rcsid[]="$Header: /afs/cs.cmu.edu/project/atk-dist/auis-6.3/overhead/util/lib/RCS/getaddr.c,v 2.12 1993/08/25 20:35:21 susan Exp $";
#endif


 

/* getaddr -- get our internet address */

#include <andrewos.h>		/* types.h */
#include <sys/socket.h>
#include <netinet/in.h>
#include <net/if.h>
#include <ifaddrs.h>

/* Return the IPv4 address of the first interface that is up and is not a
   loopback, as a long in network byte order.  Returns zero if there is
   none.  getifaddrs() is used rather than walking SIOCGIFCONF's buffer as
   an array: on BSD-derived systems that buffer holds variable-length
   records, and a fixed stride reads addresses from the wrong offsets. */
unsigned long getaddr(void)
{
    struct ifaddrs *list, *ifa;
    unsigned long addr = 0;

    if (getifaddrs(&list) != 0)
	return 0;
    for (ifa = list; ifa != NULL; ifa = ifa->ifa_next) {
	if (ifa->ifa_addr == NULL || ifa->ifa_addr->sa_family != AF_INET)
	    continue;
	if (!(ifa->ifa_flags & IFF_UP) || (ifa->ifa_flags & IFF_LOOPBACK))
	    continue;
	addr = ((struct sockaddr_in *) ifa->ifa_addr)->sin_addr.s_addr;
	if (addr != 0)
	    break;
    }
    freeifaddrs(list);
    return addr;
}

#ifdef TESTINGONLYTESTING
#include <stdio.h>
#include <arpa/inet.h>
int main(int argc, char *argv[])
{
  struct in_addr a;

  a.s_addr = getaddr();
  printf("%u == %s\n", (unsigned) a.s_addr, inet_ntoa(a));
}
#endif /* TESTINGONLYTESTING */
