package main

import (
	"bufio"
	"fmt"
	"io"
	"os"
	"strings"
)

const (
	replyOK       = "OK"
	replyBad      = "ERR bad command"
	replyTooLarge = "ERR too large"
	replyMiss     = "MISS"
	replyNotFound = "NOTFOUND"
)

// execute runs one command and returns the lines to print.
func execute(c *Cache, cmd Command) []string {
	if err := cmd.Validate(); err != nil {
		fmt.Fprintln(os.Stderr, "ERR parser:", err)
		return []string{replyBad}
	}
	switch cmd.Kind {
	case KindBlank:
		return nil
	case KindCap:
		c.SetCapacity(cmd.Num, cmd.Bytes)
		return []string{replyOK}
	case KindTick:
		c.Tick(cmd.Num)
		return []string{replyOK}
	case KindSet:
		if err := c.Set(cmd.Key, cmd.Value, cmd.TTL); err != nil {
			return []string{replyTooLarge}
		}
		return []string{replyOK}
	case KindGet:
		if v, ok := c.Get(cmd.Key); ok {
			return []string{"VALUE " + v}
		}
		return []string{replyMiss}
	case KindTouch:
		return []string{okOrNotFound(c.Touch(cmd.Key, cmd.TTL))}
	case KindDel:
		return []string{okOrNotFound(c.Delete(cmd.Key))}
	case KindStats:
		return []string{c.StatsLine()}
	case KindDump:
		return c.Snapshot()
	}
	return []string{replyBad}
}

func okOrNotFound(found bool) string {
	if found {
		return replyOK
	}
	return replyNotFound
}

// run processes the whole input and writes every reply.
func run(in io.Reader, out io.Writer) error {
	data, err := io.ReadAll(in)
	if err != nil {
		return err
	}
	w := bufio.NewWriter(out)
	c := NewCache()
	for _, line := range strings.Split(string(data), "\n") {
		for _, reply := range execute(c, ParseLine(line)) {
			if _, err := w.WriteString(reply + "\n"); err != nil {
				return err
			}
		}
	}
	if err := w.Flush(); err != nil {
		return err
	}
	if err := c.Audit(); err != nil {
		fmt.Fprintln(os.Stderr, "ERR invariant:", err)
	}
	return nil
}

func main() {
	if err := run(os.Stdin, os.Stdout); err != nil {
		fmt.Fprintln(os.Stderr, "ERR io:", err)
	}
}
