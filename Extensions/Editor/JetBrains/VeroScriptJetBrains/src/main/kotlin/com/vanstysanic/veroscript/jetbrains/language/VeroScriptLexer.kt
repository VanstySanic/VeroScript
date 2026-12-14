// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

package com.vanstysanic.veroscript.jetbrains.language

import com.intellij.lexer.LexerBase
import com.intellij.psi.TokenType
import com.intellij.psi.tree.IElementType

object VeroScriptTokens {
	val identifier = IElementType("IDENTIFIER", VeroScriptLanguage)
	val keyword = IElementType("KEYWORD", VeroScriptLanguage)
	val number = IElementType("NUMBER", VeroScriptLanguage)
	val string = IElementType("STRING", VeroScriptLanguage)
	val lineComment = IElementType("LINE_COMMENT", VeroScriptLanguage)
	val blockComment = IElementType("BLOCK_COMMENT", VeroScriptLanguage)
	val preprocessor = IElementType("PREPROCESSOR", VeroScriptLanguage)
	val operator = IElementType("OPERATOR", VeroScriptLanguage)
	val leftParen = IElementType("(", VeroScriptLanguage)
	val rightParen = IElementType(")", VeroScriptLanguage)
	val leftBrace = IElementType("{", VeroScriptLanguage)
	val rightBrace = IElementType("}", VeroScriptLanguage)
	val leftBracket = IElementType("[", VeroScriptLanguage)
	val rightBracket = IElementType("]", VeroScriptLanguage)
}

/** The editor lexer deliberately leaves semantic classification to the language server. */
class VeroScriptLexer : LexerBase() {
	private var buffer: CharSequence = ""
	private var end = 0
	private var start = 0
	private var position = 0
	private var type: IElementType? = null

	override fun start(buffer: CharSequence, startOffset: Int, endOffset: Int, initialState: Int) {
		this.buffer = buffer
		end = endOffset
		position = startOffset
		advance()
	}

	override fun getState() = 0
	override fun getTokenType() = type
	override fun getTokenStart() = start
	override fun getTokenEnd() = position
	override fun getBufferSequence() = buffer
	override fun getBufferEnd() = end

	override fun advance() {
		start = position
		if (position >= end) {
			type = null
			return
		}
		val first = buffer[position++]
		type = when {
			first.isWhitespace() -> {
				while (position < end && buffer[position].isWhitespace()) position++
				TokenType.WHITE_SPACE
			}
			first == '/' && peek('/') -> {
				position++
				while (position < end) {
					if (buffer[position] == '\n' || buffer[position] == '\r') {
						// Preprocessing splices backslash-LF/CRLF before interpreting line comments.
						val crlf = buffer[position] == '\r' && position + 1 < end && buffer[position + 1] == '\n'
						if (buffer[position - 1] != '\\' || buffer[position] == '\r' && !crlf) break
						position += if (crlf) 2
						else 1
					}
					else position++
				}
				VeroScriptTokens.lineComment
			}
			first == '/' && peek('*') -> {
				position++
				while (position < end) {
					if (buffer[position++] == '*' && peek('/')) {
						position++
						break
					}
				}
				VeroScriptTokens.blockComment
			}
			first in "rLl" && peek('"') -> {
				position++
				val raw = first == 'r'
				while (position < end) {
					val next = buffer[position++]
					if (next == '"') break
					if (!raw && next == '\\' && position < end) position++
					else if (!raw && (next == '\n' || next == '\r')) break
				}
				VeroScriptTokens.string
			}
			first == '"' || first == '\'' -> {
				while (position < end) {
					val next = buffer[position++]
					if (next == '\\' && position < end) position++
					else if (next == first || next == '\n' || next == '\r') break
				}
				VeroScriptTokens.string
			}
			first == '#' -> {
				position = scanPreprocessorDirectiveEnd(position)
				VeroScriptTokens.preprocessor
			}
			first.isDigit() || first == '.' && position < end && buffer[position].isDigit() -> {
				val matcher = numericLiteral.matcher(buffer).region(start, end)
				if (matcher.lookingAt()) position = matcher.end()
				VeroScriptTokens.number
			}
			first.isLetter() || first == '_' -> {
				while (position < end && (buffer[position].isLetterOrDigit() || buffer[position] == '_')) position++
				val word = buffer.subSequence(start, position).toString()
				if (word in keywords || isContextualConstraintKeyword(word)) VeroScriptTokens.keyword
				else VeroScriptTokens.identifier
			}
			else -> when (first) {
				'(' -> VeroScriptTokens.leftParen
				')' -> VeroScriptTokens.rightParen
				'{' -> VeroScriptTokens.leftBrace
				'}' -> VeroScriptTokens.rightBrace
				'[' -> VeroScriptTokens.leftBracket
				']' -> VeroScriptTokens.rightBracket
				else -> VeroScriptTokens.operator
			}
		}
	}

	private fun peek(character: Char) = position < end && buffer[position] == character

	private fun skipDirectiveHorizontalSpace(from: Int): Int {
		var p = from
		while (p < end) {
			val c = buffer[p]
			if (c == ' ' || c == '\t') {
				p++
			}
			else if (c == '\\' && p + 1 < end &&
				(buffer[p + 1] == '\n' || (buffer[p + 1] == '\r' && p + 2 < end && buffer[p + 2] == '\n'))) {
				p += if (buffer[p + 1] == '\r') 3 else 2
			}
			else break
		}
		return p
	}

	private fun scanPreprocessorDirectiveEnd(afterHash: Int): Int {
		var lineProbe = start - 1
		while (lineProbe >= 0 && (buffer[lineProbe] == ' ' || buffer[lineProbe] == '\t')) lineProbe--
		if (lineProbe >= 0 && buffer[lineProbe] != '\n' && buffer[lineProbe] != '\r') {
			return afterHash
		}
		val wordStart = skipDirectiveHorizontalSpace(afterHash)
		if (wordStart >= end || !(buffer[wordStart].isLetter() || buffer[wordStart] == '_')) {
			return afterHash
		}
		var wordEnd = wordStart + 1
		while (wordEnd < end && (buffer[wordEnd].isLetterOrDigit() || buffer[wordEnd] == '_')) wordEnd++
		val directive = buffer.subSequence(wordStart, wordEnd).toString()
		if (directive == "export") {
			var sawHorizontalSpace = false
			var p = wordEnd
			while (p < end) {
				val c = buffer[p]
				if (c == ' ' || c == '\t') {
					sawHorizontalSpace = true
					p++
				}
				else if (c == '\\' && p + 1 < end &&
					(buffer[p + 1] == '\n' || (buffer[p + 1] == '\r' && p + 2 < end && buffer[p + 2] == '\n'))) {
					p += if (buffer[p + 1] == '\r') 3 else 2
				}
				else break
			}
			if (sawHorizontalSpace && p + 6 <= end && buffer.subSequence(p, p + 6).toString() == "define") {
				val afterDefine = p + 6
				if (afterDefine >= end || !(buffer[afterDefine].isLetterOrDigit() || buffer[afterDefine] == '_')) {
					return afterDefine
				}
			}
		}
		return wordEnd
	}

	private fun skipForwardTrivia(from: Int): Int {
		var p = from
		while (p < end) {
			val c = buffer[p]
			if (c.isWhitespace()) {
				p++
			}
			else if (c == '/' && p + 1 < end && buffer[p + 1] == '/') {
				p += 2
				while (p < end) {
					if (buffer[p] == '\n' || buffer[p] == '\r') {
						val crlf = buffer[p] == '\r' && p + 1 < end && buffer[p + 1] == '\n'
						if (buffer[p - 1] != '\\' || (buffer[p] == '\r' && !crlf)) break
						p += if (crlf) 2 else 1
					}
					else p++
				}
			}
			else if (c == '/' && p + 1 < end && buffer[p + 1] == '*') {
				p += 2
				while (p < end) {
					if (buffer[p++] == '*' && p < end && buffer[p] == '/') {
						p++
						break
					}
				}
			}
			else break
		}
		return p
	}

	private fun findLineCommentStart(lineStart: Int, lineEnd: Int): Int {
		var p = lineStart
		while (p + 1 < lineEnd) {
			val c = buffer[p]
			if (c == '"' || c == '\'') {
				val quote = c
				p++
				while (p < lineEnd) {
					val ch = buffer[p++]
					if (ch == '\\' && p < lineEnd) p++
					else if (ch == quote) break
				}
			}
			else if (c == '/' && buffer[p + 1] == '/') {
				return p
			}
			else if (c == '/' && buffer[p + 1] == '*') {
				p += 2
				while (p + 1 < lineEnd && !(buffer[p] == '*' && buffer[p + 1] == '/')) p++
				if (p + 1 < lineEnd) p += 2
			}
			else p++
		}
		return -1
	}

	private fun skipBackwardTrivia(fromExclusive: Int): Int {
		var p = fromExclusive
		while (p > 0) {
			if (buffer[p - 1].isWhitespace()) {
				val crossedNewline = buffer[p - 1] == '\n' || buffer[p - 1] == '\r'
				p--
				while (p > 0 && buffer[p - 1].isWhitespace()) {
					if (buffer[p - 1] == '\n' || buffer[p - 1] == '\r') {
						// Stop at the first line boundary to inspect any trailing line comment.
						break
					}
					p--
				}
				if (crossedNewline && p > 0) {
					var lineStart = p - 1
					while (lineStart > 0 && buffer[lineStart - 1] != '\n' && buffer[lineStart - 1] != '\r') lineStart--
					val commentStart = findLineCommentStart(lineStart, p)
					if (commentStart >= 0) {
						p = commentStart
					}
				}
			}
			else if (p >= 2 && buffer[p - 1] == '/' && buffer[p - 2] == '*') {
				p -= 2
				while (p >= 2 && !(buffer[p - 2] == '/' && buffer[p - 1] == '*')) p--
				if (p >= 2) p -= 2 else return 0
			}
			else break
		}
		return p
	}

	private fun followsBalancedParensWithBrace(openParen: Int): Boolean {
		var p = openParen + 1
		var depth = 1
		while (p < end && depth > 0) {
			val c = buffer[p]
			when {
				c == '/' && p + 1 < end && (buffer[p + 1] == '/' || buffer[p + 1] == '*') -> {
					p = skipForwardTrivia(p)
					continue
				}
				c == '(' -> depth++
				c == ')' -> depth--
				c == ';' || c == '{' || c == '}' -> return false
			}
			p++
		}
		if (depth != 0) return false
		val after = skipForwardTrivia(p)
		return after < end && buffer[after] == '{'
	}

	private fun isControlStatementParen(closeParen: Int): Boolean {
		var p = closeParen - 1
		var depth = 1
		while (p >= 0 && depth > 0) {
			when (buffer[p]) {
				')' -> depth++
				'(' -> depth--
				';', '{', '}' -> return false
			}
			p--
		}
		if (depth != 0) return false
		val wordEnd = skipBackwardTrivia(p + 1)
		if (wordEnd <= 0 || !(buffer[wordEnd - 1].isLetterOrDigit() || buffer[wordEnd - 1] == '_')) return false
		var wordStart = wordEnd - 1
		while (wordStart > 0 && (buffer[wordStart - 1].isLetterOrDigit() || buffer[wordStart - 1] == '_')) wordStart--
		val prevWord = buffer.subSequence(wordStart, wordEnd).toString()
		return prevWord in setOf("if", "while", "for", "switch", "catch")
	}

	private fun isTemplateHeaderCloseAngle(closeAngle: Int): Boolean {
		var p = closeAngle - 1
		var depth = 1
		while (p >= 0 && depth > 0) {
			when (buffer[p]) {
				'>' -> depth++
				'<' -> depth--
				';', '{', '}' -> return false
			}
			p--
		}
		if (depth != 0) return false
		val wordEnd = skipBackwardTrivia(p + 1)
		if (wordEnd <= 0 || !(buffer[wordEnd - 1].isLetterOrDigit() || buffer[wordEnd - 1] == '_')) return false
		var wordStart = wordEnd - 1
		while (wordStart > 0 && (buffer[wordStart - 1].isLetterOrDigit() || buffer[wordStart - 1] == '_')) wordStart--
		return buffer.subSequence(wordStart, wordEnd).toString() == "template"
	}

	private fun isPrecededByWhereClause(beforeOffset: Int): Boolean {
		var p = beforeOffset
		var angleDepth = 0
		var parenDepth = 0
		while (p > 0) {
			p = skipBackwardTrivia(p)
			if (p <= 0) return false
			val c = buffer[p - 1]
			when {
				c == '>' -> { angleDepth++; p-- }
				c == '<' -> {
					if (angleDepth > 0) angleDepth--
					else return false
					p--
				}
				c == ')' -> {
					if (angleDepth == 0 && parenDepth == 0) return false
					parenDepth++
					p--
				}
				c == '(' -> {
					if (parenDepth > 0) parenDepth--
					else return false
					p--
				}
				c == ';' || c == '{' || c == '}' -> return false
				c.isLetterOrDigit() || c == '_' -> {
					val wordEnd = p
					while (p > 0 && (buffer[p - 1].isLetterOrDigit() || buffer[p - 1] == '_')) p--
					if (angleDepth == 0 && parenDepth == 0 &&
						buffer.subSequence(p, wordEnd).toString() == "where") {
						return true
					}
				}
				else -> p--
			}
		}
		return false
	}

	private fun isContextualConstraintKeyword(word: String): Boolean {
		if (word != "concept" && word != "requires") return false
		val probe = skipForwardTrivia(position)
		if (probe >= end) return false
		if (word == "requires") {
			val ch = buffer[probe]
			if (ch.isLetter() || ch == '_' || (ch == ':' && probe + 1 < end && buffer[probe + 1] == ':') || ch == '{') {
				return true
			}
			if (ch != '(') return false
			val prevEnd = skipBackwardTrivia(start)
			if (prevEnd <= 0) return false
			val prevChar = buffer[prevEnd - 1]
			if (prevChar == ')') {
				return !isControlStatementParen(prevEnd - 1)
			}
			if (prevChar == '>') {
				return isTemplateHeaderCloseAngle(prevEnd - 1) || isPrecededByWhereClause(prevEnd)
			}
			if (prevChar == '=' || prevChar == '!' || prevChar == '(' ||
				(prevChar == '&' && prevEnd >= 2 && buffer[prevEnd - 2] == '&') ||
				(prevChar == '|' && prevEnd >= 2 && buffer[prevEnd - 2] == '|')) {
				return followsBalancedParensWithBrace(probe)
			}
			if (prevChar.isLetterOrDigit() || prevChar == '_') {
				var wordStart = prevEnd - 1
				while (wordStart > 0 && (buffer[wordStart - 1].isLetterOrDigit() || buffer[wordStart - 1] == '_')) wordStart--
				val prevWord = buffer.subSequence(wordStart, prevEnd).toString()
				if (prevWord == "const" || prevWord == "override" || prevWord == "final") {
					return true
				}
				return isPrecededByWhereClause(prevEnd)
			}
			return false
		}
		var conceptProbe = probe
		if (!buffer[conceptProbe].isLetter() && buffer[conceptProbe] != '_') return false
		while (conceptProbe < end && (buffer[conceptProbe].isLetterOrDigit() || buffer[conceptProbe] == '_')) conceptProbe++
		conceptProbe = skipForwardTrivia(conceptProbe)
		if (conceptProbe < end && buffer[conceptProbe] == '<') {
			var depth = 1
			conceptProbe++
			while (conceptProbe < end && depth > 0) {
				when (buffer[conceptProbe]) {
					'<' -> depth++
					'>' -> depth--
					';', '{', '}' -> return false
				}
				conceptProbe++
			}
			if (depth != 0) return false
			conceptProbe = skipForwardTrivia(conceptProbe)
		}
		return conceptProbe < end && buffer[conceptProbe] == '='
	}

	companion object {
		private const val integerSuffix = "(?:[iI]64|[uU]64|[uU][lL]?|[lL][uU]?)?"
		private val numericLiteral = java.util.regex.Pattern.compile(
			"(?:0[xX][0-9a-fA-F_]+$integerSuffix|0[bB][01_]+$integerSuffix|" +
				"(?:[0-9][0-9_]*(?:\\.[0-9_]*)?|\\.[0-9_]+)(?:[eE][+-]?[0-9_]+)?(?:[fF]|$integerSuffix))"
		)

		internal val keywords = setOf(
			"void", "bool", "char", "short", "int", "long", "int8", "uint8", "int16", "uint16",
			"int32", "uint32", "int64", "uint64", "float", "double", "string", "wstring", "unsigned",
			"auto", "channel", "array", "map", "multimap", "set", "multiset", "queue", "priority_queue",
			"stack", "ordered_map", "ordered_multimap", "deque", "ordered_multiset", "fn", "function",
			"if", "else", "while", "do", "for", "switch", "case", "default", "return", "break", "continue",
			"fallthrough", "goto", "try", "catch", "finally", "throw", "struct", "class", "interface", "enum",
			"import", "export", "using", "typedef", "namespace", "friend", "new", "delete", "this", "const", "constexpr",
			"static", "explicit", "public", "protected", "private", "virtual", "override", "final",
			"where", "operator", "template", "in", "true", "false", "nullptr", "null"
		)
	}
}
